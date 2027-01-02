"""Stage a QEMU-only physical allocation diagnostic into a copied XNU tree."""
import argparse
import hashlib
import json
from pathlib import Path
import re

PROJECT = Path(__file__).resolve().parents[1]
TARGET = Path('drivers/iokit/MiniIOMobileFramebuffer.cpp')
TREE_TARGET = Path('iokit/Kernel/MiniIOMobileFramebuffer.cpp')
ANCHOR = '#define IOLog(...) hakios_tl(__VA_ARGS__)\n'
CALL = '\tflipStart();\n'


def stage(source, target=TARGET):
    path = source / target
    old = path.read_text(encoding='utf-8')
    if old.count(ANCHOR) != 1 or old.count(CALL) != 1 or 'cybert_dma_alloc_probe' in old:
        raise ValueError('Unexpected framebuffer source; no changes applied')
    header = (PROJECT / 'kernel/cybert/cybert_dma_page_inventory.h').read_text(encoding='utf-8')
    probe = (PROJECT / 'kernel/cybert/cybert_xnu_dma_alloc_probe.inc').read_text(encoding='utf-8')
    new = old.replace(ANCHOR, ANCHOR + '\n#include <IOKit/IODMACommand.h>\n' + header + '\n' + probe + '\n')
    new = new.replace(CALL, '\tcybert_dma_alloc_probe();\n' + CALL)
    before = hashlib.sha256(path.read_bytes()).hexdigest()
    path.write_text(new, encoding='utf-8', newline='\n')
    return {'target': target.as_posix(), 'before_sha256': before,
            'after_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
            'scope': 'QEMU-only allocation probe; no device mapping or hardware writes'}


def assess(serial, require_segments=False):
    pattern = r'CYBERT DMA ALLOC OK buffers=2 page=(\d+) pages_each=(\d+) bytes_each=(\d+) unmapped=1'
    hits = re.findall(pattern, serial)
    if len(hits) != 1 or 'CYBERT DMA ALLOC FAIL' in serial or 'panic(' in serial:
        raise ValueError('Unique successful allocation marker not found')
    page, pages, size = map(int, hits[0])
    if (page not in (4096, 16384) or size != pages * page or
            size != (4992 * 2712 + page - 1) // page * page):
        raise ValueError('Inconsistent allocation geometry')
    result = {'buffers': 2, 'page_bytes': page, 'pages_each': pages, 'bytes_each': size,
            'allocation_inventory_reported': True, 'device_mapping_verified': False,
            'scope': 'Kernel diagnostic marker only; not an IOMMU or iOS boot verdict'}
    segments = re.findall(r'CYBERT DMA SEGMENTS OK front=(\d+) back=(\d+) pages_each=(\d+) unmapped=1', serial)
    if require_segments or 'CYBERT DMA SEGMENTS' in serial:
        if len(segments) != 1:
            raise ValueError('Unique successful unmapped segment marker not found')
        front, back, n = map(int, segments[0])
        if n != pages or not 1 <= front <= pages or not 1 <= back <= pages:
            raise ValueError('Inconsistent unmapped segments')
        result.update(unmapped_segments_match=True, front_segments=front, back_segments=back)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--stage-copy', type=Path)
    group.add_argument('--stage-tree-copy', type=Path,
                       help='Stage in already assembled isolated XNU tree, not its overlay repository')
    group.add_argument('--serial', type=Path)
    parser.add_argument('--require-segments', action='store_true')
    args = parser.parse_args()
    if args.stage_tree_copy:
        print(json.dumps(stage(args.stage_tree_copy, TREE_TARGET), indent=2))
    elif args.stage_copy:
        print(json.dumps(stage(args.stage_copy), indent=2))
    else:
        print(json.dumps(assess(args.serial.read_text(errors='replace'), args.require_segments), indent=2))


if __name__ == '__main__':
    main()
