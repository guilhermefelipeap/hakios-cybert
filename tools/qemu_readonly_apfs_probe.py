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


def probe(out, expected, seconds, command, extra=None):
    samples = {GUEST_FILE: expected, **(extra or {})}
    deadline = time.monotonic() + seconds
    result = {"shell_ready": False, "mount_confirmed": False,
              "guest_file_hash_matches": False,
              "expected_bytes": len(expected), "expected_fnv1a": fnv1a(expected),
              "scope": "Diagnostic read-only mount and noncryptographic file comparison only"}
    buffer = bytearray()
    state = "shell"
    cursor = 0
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
                                sock.sendall(("hash " + " ".join(samples) + "\n").encode())
                                state = "hash"
                    elif state == "hash":
                        if all(hash_pattern(path).search(buffer, cursor) for path in samples):
                            break
                else:
                    raise TimeoutError("Diagnostic serial probe timed out at " + state)
        except (OSError, RuntimeError) as exc:
            result["error"] = str(exc)
        finally:
            if state == "hash":
                result["file_samples"] = sample_results(buffer[cursor:], samples)
                first = result["file_samples"][GUEST_FILE]
                result["guest_bytes"] = first["guest_bytes"]
                result["guest_fnv1a"] = first["guest_fnv1a"]
                result["guest_file_hash_matches"] = first["matches"]
                result["all_file_samples_match"] = all(
                    item["matches"] for item in result["file_samples"].values()
                )
                if not result["all_file_samples_match"]:
                    result.setdefault("error", "One or more file samples missing or mismatched")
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
    return probe(args.out.resolve(), expected, args.seconds, command, extra)


if __name__ == "__main__":
    raise SystemExit(main())
