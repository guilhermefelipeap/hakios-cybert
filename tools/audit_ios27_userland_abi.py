"""Read-only Mach-O metadata comparison for the two sampled iOS executables.

Correlates a diagnostic file-read report with local reference bytes. Does not
load, modify, authenticate, authorize or execute any original executable.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from audit_ios27_kernel_abi import macho_metadata, packed_version
from qemu_readonly_apfs_probe import EXTRA_FILES, fnv1a

LC_LOAD_DYLINKER = 0xE
LC_ID_DYLINKER = 0xF
LC_CODE_SIGNATURE = 0x1D
LC_MAIN = 0x80000028
LC_RPATH = 0x8000001C
DYLIB_COMMANDS = {
    0xC: "load", 0x80000018: "weak", 0x8000001F: "reexport",
    0x20: "lazy", 0x80000023: "upward",
}
SIZE_LIMIT = 32 * 1024 * 1024


def command_string(data, pos, size, minimum):
    if size < minimum:
        raise ValueError("Truncated string command")
    offset = struct.unpack_from("<I", data, pos + 8)[0]
    if not minimum <= offset < size:
        raise ValueError("Invalid load command string offset")
    tail = data[pos + offset:pos + size]
    if b"\0" not in tail or not tail.split(b"\0", 1)[0]:
        raise ValueError("Missing load command string")
    return tail.split(b"\0", 1)[0].decode("utf-8")


def inspect_userland(data):
    result = macho_metadata(data)
    _, _, _, filetype, count, _, _, _ = struct.unpack_from("<8I", data)
    result["file_type"] = {2: "MH_EXECUTE", 7: "MH_DYLINKER"}.get(
        filetype, result["file_type"])
    result.update(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                  dylinker=[], dependencies=[], rpaths=[], entry_command_present=False,
                  code_signature_range_present=False)
    pos = 32
    for _ in range(count):
        cmd, size = struct.unpack_from("<II", data, pos)
        if cmd in (LC_LOAD_DYLINKER, LC_ID_DYLINKER):
            result["dylinker"].append({"kind": "load" if cmd == LC_LOAD_DYLINKER else "id",
                                       "path": command_string(data, pos, size, 12)})
        elif cmd in DYLIB_COMMANDS:
            path = command_string(data, pos, size, 24)
            _, current, compatibility = struct.unpack_from("<III", data, pos+12)
            result["dependencies"].append({"kind": DYLIB_COMMANDS[cmd], "path": path,
                                           "current_version": packed_version(current),
                                           "compatibility_version": packed_version(compatibility)})
        elif cmd == LC_RPATH:
            result["rpaths"].append(command_string(data, pos, size, 12))
        elif cmd == LC_MAIN:
            if size != 24:
                raise ValueError("Invalid entry command size")
            result["entry_command_present"] = True
        elif cmd == LC_CODE_SIGNATURE:
            if size != 16 or result["code_signature_range_present"]:
                raise ValueError("Invalid code signature command")
            offset, length = struct.unpack_from("<II", data, pos+8)
            if not length or offset + length > len(data):
                raise ValueError("Code signature range exceeds file")
            result["code_signature_range_present"] = True
        pos += size
    return result


def confined_read(root, guest):
    source = (root / guest.removeprefix("/mnt/")).resolve(strict=True)
    if not source.is_relative_to(root) or not source.is_file():
        raise ValueError("Sample is not a file within the local reference root")
    if not 0 < source.stat().st_size <= SIZE_LIMIT:
        raise ValueError("Sample size outside audit bound")
    return source.read_bytes()


def correlate_sample(data, sample):
    return (sample.get("matches") is True
            and sample.get("expected_bytes") == sample.get("guest_bytes") == len(data)
            and sample.get("expected_fnv1a") == sample.get("guest_fnv1a") == fnv1a(data))


def audit(root, evidence, kernel_data):
    if not (evidence.get("mount_confirmed") is True
            and evidence.get("all_file_samples_match") is True
            and evidence.get("qemu_process_exit_status") == 0):
        raise ValueError("Expected successful multi-file QEMU mount report")
    records = {}
    for guest in EXTRA_FILES:
        data = confined_read(root, guest)
        meta = inspect_userland(data)
        meta["matches_readonly_probe"] = correlate_sample(data, evidence.get("file_samples", {}).get(guest, {}))
        records[guest] = meta
    kernel = macho_metadata(kernel_data)
    return {
        "adapted_kernel": {key: kernel[key] for key in ("architecture", "cpu_subtype", "build_versions", "file_type")},
        "original_executables": records,
        "all_executable_samples_match": all(item["matches_readonly_probe"] for item in records.values()),
        "same_architecture_label": all(item["architecture"] == kernel["architecture"] for item in records.values()),
        "abi_compatibility_verified": False,
        "runtime_pac_verified": False,
        "signature_verified": False,
        "execution_authorized_by_audit": False,
        "scope": "Static Mach-O metadata and noncryptographic read evidence only; dylib names may resolve in a shared cache",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rootfs", type=Path)
    parser.add_argument("readonly_probe_json", type=Path)
    parser.add_argument("adapted_kernel", type=Path)
    args = parser.parse_args()
    if not 0 < args.adapted_kernel.stat().st_size <= 256 * 1024 * 1024:
        parser.error("Kernel size outside audit bound")
    if args.readonly_probe_json.stat().st_size > 1024 * 1024:
        parser.error("Probe report exceeds audit bound")
    result = audit(args.rootfs.resolve(strict=True),
                   json.loads(args.readonly_probe_json.read_text()),
                   args.adapted_kernel.read_bytes())
    print(json.dumps(result, indent=2))
    return 0 if result["all_executable_samples_match"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
