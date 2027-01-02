"""Match declared launchd dependencies to original dyld cache metadata, read-only."""
import argparse
import json
import struct
from pathlib import Path

from audit_ios27_cache_addresses import mappings
from audit_ios27_kernel_abi import packed_version
from audit_ios27_userland_abi import command_string, inspect_userland, confined_read

IMAGE = struct.Struct("<QQQII")
LC_ID_DYLIB = 0xD


def image_index(path):
    """Main-cache image index; old/new header layout as in upstream pacstrip.c."""
    size = path.stat().st_size
    with path.open("rb") as file:
        header = file.read(0x1c8)
        if len(header) < 32 or not header.startswith(b"dyld_v1"):
            raise ValueError("Not a dyld cache header")
        mapping_offset = struct.unpack_from("<I", header, 16)[0]
        field = 0x1c0 if mapping_offset >= 0x1c8 else 0x18
        if len(header) < field + 8 or mapping_offset > size:
            raise ValueError("Truncated cache header")
        offset, count = struct.unpack_from("<II", header, field)
        if not count or count > 100000 or offset < 32 or offset + count * IMAGE.size > size:
            raise ValueError("Invalid or absent main image table")
        file.seek(offset)
        rows = file.read(count * IMAGE.size)
        if len(rows) != count * IMAGE.size:
            raise ValueError("Truncated main image table")
        result = {}
        for addr, _, _, nameoff, _ in IMAGE.iter_unpack(rows):
            if not addr or nameoff >= size:
                raise ValueError("Invalid image address or name offset")
            file.seek(nameoff)
            raw = file.read(min(4096, size-nameoff))
            if b"\0" not in raw:
                raise ValueError("Unterminated image path")
            name = raw.split(b"\0", 1)[0].decode("utf-8")
            if not name.startswith("/"):
                raise ValueError("Unexpected image path")
            if name in result and result[name] != addr:
                raise ValueError("Conflicting duplicate image path")
            result[name] = addr
        return result


def image_identity(blob):
    if len(blob) < 32:
        raise ValueError("Truncated Mach-O header")
    magic, cpu, subtype, kind, count, size, _, _ = struct.unpack_from("<8I", blob)
    if magic != 0xfeedfacf or cpu != 0x0100000c or kind != 6:
        raise ValueError("Expected ARM64 MH_DYLIB")
    end = 32 + size
    if end > len(blob) or count > size//8:
        raise ValueError("Invalid load command region")
    identity = None
    pos = 32
    for _ in range(count):
        if pos+8 > end:
            raise ValueError("Truncated command")
        cmd, length = struct.unpack_from("<II", blob, pos)
        if length < 8 or length % 8 or pos+length > end:
            raise ValueError("Invalid command length")
        if cmd == LC_ID_DYLIB:
            if identity:
                raise ValueError("Duplicate library identity")
            name = command_string(blob, pos, length, 24)
            _, current, compat = struct.unpack_from("<III", blob, pos+12)
            identity = {"install_name": name, "current_version": packed_version(current),
                        "compatibility_version": packed_version(compat),
                        "architecture": "ARM64e" if subtype & 0xffffff == 2 else "ARM64"}
        pos += length
    if pos != end or identity is None:
        raise ValueError("Missing identity or command size mismatch")
    return identity


def mapped_identity(address, regions):
    hits = [(path, off + address-start, start+length-address)
            for path, start, length, off in regions if start <= address < start+length]
    if len(hits) != 1:
        raise ValueError("Cache header mapping missing or ambiguous")
    path, offset, remaining = hits[0]
    with path.open("rb") as file:
        file.seek(offset)
        header = file.read(min(32, remaining))
        if len(header) != 32:
            raise ValueError("Truncated mapped header")
        size = struct.unpack_from("<I", header, 20)[0]
        if size > 1024*1024 or 32+size > remaining:
            raise ValueError("Mapped command region exceeds bound")
        blob = header + file.read(size)
    return image_identity(blob)


def version_tuple(value):
    return tuple(int(part) for part in value.split("."))


def audit(root, cache):
    original = inspect_userland(confined_read(root, "/mnt/sbin/launchd"))
    main = cache / "dyld_shared_cache_arm64e"
    if main.is_symlink() or not main.is_file():
        raise ValueError("Expected the original main arm64e cache file")
    index = image_index(main)
    regions, skipped = [], []
    for path in sorted(cache.glob("dyld_shared_cache_arm64e*")):
        if not path.is_file() or path.is_symlink():
            continue
        try:
            regions.extend((path, start, length, off)
                           for start, length, off, _, _ in mappings(path))
        except (OSError, ValueError) as exc:
            skipped.append({"file": path.name, "error": str(exc)})
    rows = []
    for dep in original["dependencies"]:
        name = dep["path"]
        row = {**dep, "found_in_main_index": name in index}
        if name in index:
            try:
                identity = mapped_identity(index[name], regions)
                row["cached_identity"] = identity
                row["install_name_matches"] = identity["install_name"] == name
                row["declared_minimum_met"] = (
                    version_tuple(identity["current_version"]) >= version_tuple(dep["compatibility_version"]))
            except (OSError, ValueError) as exc:
                row["metadata_error"] = str(exc)
        rows.append(row)
    required = [r for r in rows if r["kind"] != "weak"]
    return {"main_image_count": len(index), "mappings_parsed": len(regions),
            "unparsed_cache_files": skipped, "dependencies": rows,
            "all_required_names_indexed": bool(required) and all(r["found_in_main_index"] for r in required),
            "all_required_metadata_matches": bool(required) and all(
                r.get("install_name_matches") and r.get("declared_minimum_met") for r in required),
            "runtime_resolution_verified": False, "abi_compatibility_verified": False,
            "scope": "Direct dependencies only; static index and declared version metadata, no execution or trust verification"}


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("rootfs", type=Path)
    p.add_argument("cache_directory", type=Path)
    args = p.parse_args()
    print(json.dumps(audit(args.rootfs.resolve(strict=True), args.cache_directory.resolve(strict=True)), indent=2))
