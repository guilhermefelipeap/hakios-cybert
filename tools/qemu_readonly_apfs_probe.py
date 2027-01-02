"""Fixed-command diagnostic console probe; no execution from the attached disk."""

import argparse
import json
import plistlib
import re
import socket
import subprocess
import time
from pathlib import Path

GUEST_FILE = "/mnt/System/Library/CoreServices/SystemVersion.plist"
EXTRA_FILES = ("/mnt/sbin/launchd", "/mnt/usr/lib/dyld")
SHELL_READY = b"a shell on the console: help lists what it can do"
PROMPT = re.compile(rb"(?:^|[\r\n])# ")
MOUNT_OK = re.compile(rb"(?:^|[\r\n])/dev/rvblk0 on /mnt[\r\n]")
def hash_pattern(guest_path):
    return re.compile(
        rb"(?:^|[\r\n])" + re.escape(guest_path.encode())
        + rb": (\d+) bytes in \d+ ms, fnv1a ([0-9a-f]{16})[\r\n]"
    )


HASH_RESULT = hash_pattern(GUEST_FILE)


def fnv1a(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def hash_matches(blob, expected):
    match = HASH_RESULT.search(blob)
    return bool(match and int(match[1]) == len(expected)
                and match[2].decode() == fnv1a(expected))


def sample_results(blob, samples):
    results = {}
    for path, data in samples.items():
        match = hash_pattern(path).search(blob)
        digest = fnv1a(data)
        results[path] = {
            "expected_bytes": len(data), "expected_fnv1a": digest,
            "guest_bytes": int(match[1]) if match else None,
            "guest_fnv1a": match[2].decode() if match else None,
            "matches": bool(match and int(match[1]) == len(data)
                            and match[2].decode() == digest),
        }
    return results


def runtime_plan(samples):
    """Only diagnostic commands; file mappings are PROT_READ/MAP_PRIVATE."""
    plan = []
    for path in EXTRA_FILES:
        if path not in samples:
            raise ValueError("Runtime probe requires both original file samples")
        line = (rb"(?:^|[\r\n])mmap: " + re.escape(path.encode()) +
                rb", " + str(len(samples[path])).encode() +
                rb" bytes: its pages and its reads agree[\r\n]")
        plan.append(("mmap " + path, re.compile(line)))
    plan.extend([
        ("mach 128", re.compile(rb"(?:^|[\r\n])mach: 128 messages to itself through a port, \d+ ns each[\r\n]")),
        ("threads 8", re.compile(rb"(?:^|[\r\n])threads: 8 threads on 8 processors did in \d+ ms what one does in \d+ ms[\r\n]")),
    ])
    return plan


def probe(out, expected, seconds, command, extra=None, runtime=False):
    samples = {GUEST_FILE: expected, **(extra or {})}
    plan = runtime_plan(samples) if runtime else []
    completed = []
    deadline = time.monotonic() + seconds
    result = {"shell_ready": False, "mount_confirmed": False,
              "guest_file_hash_matches": False,
              "expected_bytes": len(expected), "expected_fnv1a": fnv1a(expected),
              "scope": "Diagnostic read-only mount and noncryptographic file comparison only"}
    buffer = bytearray()
    state = "shell"
    cursor = 0
    hash_cursor = None
    result["runtime_diagnostics_requested"] = runtime
    with (out / "qemu-startup.log").open("wb") as startup, (out / "serial.log").open("wb") as log:
        proc = subprocess.Popen(command, cwd=out, stdin=subprocess.DEVNULL,
                                stdout=startup, stderr=startup)
        try:
            with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
                sock.settimeout(0.2)
                while time.monotonic() < deadline:
                    if proc.poll() is not None:
                        raise RuntimeError("QEMU exited before serial connection")
                    try:
                        sock.connect(str(out / "serial.sock"))
                        break
                    except (FileNotFoundError, ConnectionRefusedError, TimeoutError):
                        time.sleep(0.1)
                else:
                    raise TimeoutError("Serial socket connection timed out")
                while time.monotonic() < deadline:
                    try:
                        chunk = sock.recv(65536)
                    except TimeoutError:
                        continue
                    if not chunk:
                        raise RuntimeError("Serial connection closed")
                    log.write(chunk)
                    log.flush()
                    buffer.extend(chunk)
                    if len(buffer) > 16 * 1024 * 1024:
                        raise RuntimeError("Serial evidence exceeded 16 MiB")
                    if b"panic(" in buffer:
                        raise RuntimeError("Guest panic observed")
                    if state == "shell":
                        ready = buffer.find(SHELL_READY)
                        if ready >= 0 and PROMPT.search(buffer, ready):
                            result["shell_ready"] = True
                            cursor = len(buffer)
                            sock.sendall(b"mount apfs /dev/rvblk0 /mnt\n")
                            state = "mount"
                    elif state == "mount":
                        mounted = MOUNT_OK.search(buffer, cursor)
                        if b"mount: not mounted," in buffer[cursor:]:
                            raise RuntimeError("Guest reported mount failure")
                        if mounted:
                            result["mount_confirmed"] = True
                            if PROMPT.search(buffer, mounted.end() - 1):
                                cursor = len(buffer)
                                hash_cursor = cursor
                                sock.sendall(("hash " + " ".join(samples) + "\n").encode())
                                state = "hash"
                    elif state == "hash":
                        hits = [hash_pattern(path).search(buffer, cursor) for path in samples]
                        if all(hits):
                            if not all(row["matches"] for row in sample_results(buffer[cursor:], samples).values()):
                                raise RuntimeError("File sample mismatch")
                            if not runtime:
                                break
                            if PROMPT.search(buffer, max(hit.end() for hit in hits)-1):
                                cursor = len(buffer)
                                sock.sendall((plan[0][0] + "\n").encode())
                                state = "runtime"
                    elif state == "runtime":
                        name, pattern = plan[len(completed)]
                        hit = pattern.search(buffer, cursor)
                        if hit and (len(completed) == len(plan)-1 or PROMPT.search(buffer, hit.end()-1)):
                            completed.append({"command": name, "passed": True,
                                              "observed": hit.group().decode().strip()})
                            if len(completed) == len(plan):
                                break
                            cursor = len(buffer)
                            sock.sendall((plan[len(completed)][0] + "\n").encode())
                else:
                    raise TimeoutError("Diagnostic serial probe timed out at " + state)
        except (OSError, RuntimeError) as exc:
            result["error"] = str(exc)
        finally:
            if hash_cursor is not None:
                result["file_samples"] = sample_results(buffer[hash_cursor:], samples)
                first = result["file_samples"][GUEST_FILE]
                result["guest_bytes"] = first["guest_bytes"]
                result["guest_fnv1a"] = first["guest_fnv1a"]
                result["guest_file_hash_matches"] = first["matches"]
                result["all_file_samples_match"] = all(
                    item["matches"] for item in result["file_samples"].values()
                )
                if not result["all_file_samples_match"]:
                    result.setdefault("error", "One or more file samples missing or mismatched")
            if runtime:
                result["runtime_diagnostics"] = completed
                result["all_runtime_diagnostics_passed"] = len(completed) == len(plan)
                result["scope"] = "Diagnostic program only: read-only file page-in, self IPC and thread work; no original executable execution or ABI verdict"
                if not result["all_runtime_diagnostics_passed"]:
                    result.setdefault("error", "One or more runtime diagnostics not confirmed")
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
            result["qemu_process_exit_status"] = proc.returncode
    (out / "readonly-probe.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
    return 0 if result.get("all_file_samples_match") and "error" not in result else 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--expected-plist", type=Path, required=True)
    parser.add_argument("--expected-root", type=Path,
                        help="Compare fixed launchd/dyld samples as data only")
    parser.add_argument("--runtime-diagnostics", action="store_true",
                        help="Run fixed read-only mmap and diagnostic self-IPC/thread probes")
    parser.add_argument("--seconds", type=int, required=True)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    expected = args.expected_plist.read_bytes()
    info = plistlib.loads(expected)
    if not (0 < len(expected) <= 65536 and info.get("ProductBuildVersion") == "24B119"
            and info.get("ProductVersion") == "27.2"):
        parser.error("Expected a local SystemVersion.plist for 27.2 / 24B119")
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command or not 30 <= args.seconds <= 300:
        parser.error("Expected QEMU command and 30..300 seconds")
    extra = {}
    if args.expected_root:
        root = args.expected_root.resolve(strict=True)
        for path in EXTRA_FILES:
            source = (root / path.removeprefix("/mnt/")).resolve(strict=True)
            if not source.is_relative_to(root) or not source.is_file():
                parser.error("Expected an ordinary local sample within the source root")
            if not 0 < source.stat().st_size <= 32 * 1024 * 1024:
                parser.error("Local sample exceeds allowed size or is empty")
            extra[path] = source.read_bytes()
    if args.runtime_diagnostics and not args.expected_root:
        parser.error("Runtime diagnostics require --expected-root")
    return probe(args.out.resolve(), expected, args.seconds, command, extra,
                 args.runtime_diagnostics)


if __name__ == "__main__":
    raise SystemExit(main())
