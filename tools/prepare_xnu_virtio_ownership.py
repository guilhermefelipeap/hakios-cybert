"""Stage a bounded, device-owned bounce allocation into an isolated XNU copy."""
import argparse
import hashlib
import json
from pathlib import Path

TARGET = Path('bsd/dev/board/virtio_blk.c')
PROJECT = Path(__file__).resolve().parents[1]


def transform(old):
    def replace(before, after):
        nonlocal old
        if old.count(before) != 1:
            raise ValueError('Unexpected VirtIO source anchor; no changes applied: ' + before[:80])
        old = old.replace(before, after)

    header = (PROJECT / 'kernel/cybert/cybert_virtio_ownership.h').read_text()
    replace('#define QUEUE_SIZE              64', header + '\n#define QUEUE_SIZE              64')
    replace('\tvm_offset_t          page;\n', '\tvm_offset_t          page;\n\tvm_offset_t          dma_bounce; /* owned by device instance until VM teardown */\n\tenum cybert_virtio_owner dma_owner;\n')
    replace('vm_offset_t va = (vm_offset_t)data;', 'vm_offset_t va = d->dma_bounce;')
    replace(''' * One read.  `data` is kernel memory that need not be page aligned and whose pages need
 * not be next to each other in physical memory, so it goes on the queue a page at a time.''', ''' * One read. Only the device-owned bounce allocation goes on the queue.
 * The caller's kernel destination is copied after independently checked completion.''')
    replace('if (len == 0 || len > BLK_MAX_XFER)', 'if (!data || !va || len == 0 || len > BLK_MAX_XFER || len % VIRTIO_BLK_SECTOR)')
    replace('(offset + len) / VIRTIO_BLK_SECTOR > d->capacity', 'len / VIRTIO_BLK_SECTOR > d->capacity - offset / VIRTIO_BLK_SECTOR')
    replace('\tlck_mtx_lock(&d->lock);\n\n\td->hdr->type', '\tlck_mtx_lock(&d->lock);\n\tif (!blk_ready || d->dma_owner != CYBERT_VIRTIO_IDLE) {\n\t\tlck_mtx_unlock(&d->lock);\n\t\treturn EIO;\n\t}\n\n\td->hdr->type')
    replace('\t\td->desc[idx].addr = kvtophys(at);', '\t\td->desc[idx].addr = kvtophys(at);\n\t\tif (!d->desc[idx].addr) {\n\t\t\tlck_mtx_unlock(&d->lock);\n\t\t\treturn EIO;\n\t\t}')
    replace('\td->avail->flags = AVAIL_F_NO_INTERRUPT;', '\tif (cybert_virtio_begin(&d->dma_owner)) {\n\t\tlck_mtx_unlock(&d->lock);\n\t\treturn EIO;\n\t}\n\td->avail->flags = AVAIL_F_NO_INTERRUPT;')
    replace('\t\t\td->seen = d->used->idx;\n\t\t\tVIRTIO_USED_READ_BARRIER();     /* (the status byte after the index) */\n\t\t\tbreak;', '''\t\t\tuint16_t observed = d->used->idx;
\t\t\tVIRTIO_USED_READ_BARRIER();
\t\t\tunsigned slot = d->seen % QUEUE_SIZE;
\t\t\tif (cybert_virtio_complete(&d->dma_owner, d->seen, observed,
\t\t\t    d->used->ring[slot].id, d->used->ring[slot].len, (uint32_t)len, *d->status)) {
\t\t\t\tblk_ready = false;
\t\t\t\tprintf("CYBERT VIRTIO DMA QUARANTINED completion\\n");
\t\t\t\tlck_mtx_unlock(&d->lock);
\t\t\t\treturn EIO;
\t\t\t}
\t\t\td->seen = observed;
\t\t\tbreak;''')
    replace('\t\t\tblk_ready = false;\n\t\t\tlck_mtx_unlock(&d->lock);\n\t\t\treturn EIO;', '\t\t\tcybert_virtio_quarantine(&d->dma_owner);\n\t\t\tblk_ready = false;\n\t\t\tprintf("CYBERT VIRTIO DMA QUARANTINED timeout\\n");\n\t\t\tlck_mtx_unlock(&d->lock);\n\t\t\treturn EIO;')
    replace("The request stays the device's (its descriptors on the ring, the caller's buffer behind them)", "The request stays the device's (its descriptors and instance-owned bounce)")
    replace('''\tif (*d->status != VIRTIO_BLK_S_OK) {
\t\tprintf("virtio-blk: a read of %lu bytes at %llu failed with status %u\\n",
\t\t    (unsigned long)len, offset, *d->status);
\t\terror = EIO;
\t}''', '''\t/* Only the permanently owned bounce was exposed to the device. Copy
\t * into the caller's memory while serialized, after confirmed completion. */
\tmemcpy(data, (const void *)va, len);''')
    replace('\treg_write(d, VIRTIO_QUEUE_NUM, QUEUE_SIZE);', '''\t/* Allocate once before enabling the queue; never release on a timeout.
\t * Both block and character callers are isolated from outstanding DMA. */
\tif (kmem_alloc(kernel_map, &d->dma_bounce, BLK_MAX_XFER,
\t    KMA_KOBJECT | KMA_ZERO | KMA_DATA, VM_KERN_MEMORY_IOKIT) != KERN_SUCCESS) {
\t\treturn false;
\t}
\td->dma_owner = CYBERT_VIRTIO_IDLE;
\tprintf("CYBERT VIRTIO DMA OWNED BOUNCE bytes=%u\\n", (unsigned)BLK_MAX_XFER);
\treg_write(d, VIRTIO_QUEUE_NUM, QUEUE_SIZE);''')
    return old


def stage(root):
    root = root.resolve(strict=True)
    path = (root / TARGET).resolve(strict=True)
    if not path.is_relative_to(root) or not (root / 'osfmk').is_dir():
        raise ValueError('Expected an isolated assembled XNU tree')
    before = path.read_bytes()
    new = transform(before.decode('utf-8').replace('\r\n', '\n'))
    path.write_text(new, encoding='utf-8', newline='\n')
    return {'target': str(TARGET), 'before_sha256': hashlib.sha256(before).hexdigest(),
            'after_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
            'scope': 'QEMU VirtIO owned bounce; no mapper, no physical device'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage-tree-copy', type=Path, required=True)
    print(json.dumps(stage(parser.parse_args().stage_tree_copy), indent=2))
