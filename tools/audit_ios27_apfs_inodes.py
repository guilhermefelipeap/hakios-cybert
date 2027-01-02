"""Read-only directory-entry versus inode accounting for an original APFS volume."""
import argparse
from collections import Counter
import importlib.util
import json
from pathlib import Path

from audit_ios27_apfs_layout import READER, ReadOnlyRaw, detect_image_format


def census_inodes(volume, root_id=2, limit=2_000_000):
    counts = Counter()
    regular_refs = Counter()
    seen_dirs = {root_id}
    pending = [root_id]
    repeat_directory_refs = 0
    while pending:
        directory = pending.pop()
        for _, fid, dtype in volume.dir_entries(directory):
            counts[dtype] += 1
            if counts.total() > limit:
                raise ValueError("Directory entry bound exceeded")
            if dtype == 4:
                if fid in seen_dirs:
                    repeat_directory_refs += 1
                else:
                    seen_dirs.add(fid)
                    pending.append(fid)
            elif dtype == 8:
                regular_refs[fid] += 1
    unique_files = len(regular_refs)
    file_entries = counts[8]
    extra_refs = file_entries - unique_files
    multi = [(fid, n) for fid, n in regular_refs.items() if n > 1]
    nlink_matches, nlink_mismatches, unreadable = 0, 0, 0
    for fid, observed in multi:
        inode = volume.inode(fid)
        if inode is None or not inode.is_reg:
            unreadable += 1
        elif inode.nlink == observed:
            nlink_matches += 1
        else:
            nlink_mismatches += 1
    return {
        "directory_entries": counts.total(),
        "regular_file_entries": file_entries,
        "unique_regular_file_ids": unique_files,
        "extra_regular_file_references": extra_refs,
        "regular_ids_with_multiple_entry_references": len(multi),
        "multiply_referenced_ids_with_matching_nlink": nlink_matches,
        "multiply_referenced_ids_with_different_nlink": nlink_mismatches,
        "multiply_referenced_ids_unreadable_or_not_regular": unreadable,
        "directories_visited_excluding_root": len(seen_dirs)-1,
        "repeated_directory_references": repeat_directory_refs,
        "symlink_entries": counts[10],
        "other_entries": counts.total()-counts[4]-counts[8]-counts[10],
        "superblock_regular_files": volume.num_files,
        "unique_regular_ids_match_superblock": unique_files == volume.num_files,
        "extra_references_explain_file_count_difference": (
            repeat_directory_refs == 0 and unique_files == volume.num_files
            and extra_refs == file_entries-volume.num_files),
        "scope": "Reachable directory entries and repeated regular-file IDs only; not full data, seal or trust verification",
    }


def audit(path, reader_path=READER):
    path = path.resolve(strict=True)
    if detect_image_format(path) != "raw-apfs":
        raise ValueError("Only raw APFS input accepted")
    spec = importlib.util.spec_from_file_location("cybert_inode_reader", reader_path)
    reader = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(reader)
    with path.open("rb") as stream:
        raw = ReadOnlyRaw(stream, path)
        reader.open_image = lambda _: raw
        container = reader.Container(str(path))
        volume = reader.pick_volume(container, None)
        result = census_inodes(volume, reader.ROOT_DIR_INO_NUM)
        result.update(volume=volume.volname, role=volume.role,
                      metadata_checksums_checked=container.blocks.cksum_checked,
                      bad_metadata_checksums=container.blocks.cksum_bad,
                      full_filesystem_integrity_verified=False,
                      system_seal_verified=False, trust_chain_verified=False,
                      device_installation_ready=False)
        return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--reader", type=Path, default=READER)
    args = parser.parse_args()
    print(json.dumps(audit(args.image, args.reader.resolve(strict=True)), indent=2))
