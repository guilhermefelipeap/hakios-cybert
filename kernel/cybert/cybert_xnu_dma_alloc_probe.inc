/* Inserted ONLY into an isolated diagnostic XNU build. No device mappings,
 * no MMIO, and no proprietary userland. Normal board drivers are unchanged. */
static int cybert_dma_query_page(void *opaque, uint64_t offset, uint64_t *pa, uint64_t *length)
{
    IOBufferMemoryDescriptor *mem = static_cast<IOBufferMemoryDescriptor *>(opaque);
    IOByteCount got = 0;
    *pa = mem->getPhysicalSegment(offset, &got, kIOMemoryMapperNone);
    *length = got;
    return *pa ? 0 : -1;
}

/* Only an unmapped IODMACommand: no system mapper or bus translation is used.
 * Compare every returned segment against the independently held inventory. */
static bool cybert_dma_segments(IOBufferMemoryDescriptor *mem, const uint64_t *pages,
                                unsigned count, unsigned page, unsigned *segments)
{
    auto cmd = IODMACommand::withSpecification(IODMACommand::OutputHost64,
        64, 0, IODMACommand::kUnmapped, 0, page, NULL);
    if (!cmd) return false;
    bool ok = cmd->setMemoryDescriptor(mem, false) == kIOReturnSuccess;
    bool prepared = ok && cmd->prepare() == kIOReturnSuccess;
    ok = prepared;
    UInt64 offset = 0;
    const UInt64 bytes = (UInt64)count * page;
    *segments = 0;
    while (ok && offset < bytes) {
        IODMACommand::Segment64 seg = {};
        UInt32 n = 1;
        UInt64 start = offset;
        ok = cmd->gen64IOVMSegments(&offset, &seg, &n) == kIOReturnSuccess &&
            n == 1 && seg.fLength != 0 && seg.fLength <= bytes - start &&
            seg.fLength % page == 0 && seg.fIOVMAddr % page == 0 &&
            seg.fIOVMAddr <= UINT64_MAX - seg.fLength && offset == start + seg.fLength;
        if (ok) {
            for (UInt64 delta = 0; delta < seg.fLength; delta += page) {
                if (pages[(start + delta) / page] != seg.fIOVMAddr + delta) {
                    ok = false;
                    break;
                }
            }
            ++*segments;
        }
    }
    if (prepared && cmd->complete() != kIOReturnSuccess) ok = false;
    if (cmd->clearMemoryDescriptor(false) != kIOReturnSuccess) ok = false;
    return ok && offset == bytes && *segments != 0;
}

static void cybert_dma_alloc_probe(void)
{
    const struct hakios_board *board = hakios_board();
    if (board == NULL || board->name == NULL || strcmp(board->name, "qemu-virt") != 0)
        return;
    const unsigned pitch = 4992, height = 2712;
    const unsigned page = PAGE_SIZE;
    if (page != 4096u && page != 16384u) {
        IOLog("CYBERT DMA ALLOC FAIL page-size\n");
        return;
    }
    const uint64_t bytes = ((uint64_t)pitch * height + page - 1u) & ~(uint64_t)(page - 1u);
    const unsigned count = (unsigned)(bytes / page);
    const size_t inventory_bytes = (size_t)count * 2u * sizeof(uint64_t);
    uint64_t *inventory = (uint64_t *)IOMalloc(inventory_bytes);
    IOBufferMemoryDescriptor *mem[2] = {NULL, NULL};
    bool held[2] = {false, false};
    unsigned segments[2] = {0, 0};
    bool ok = inventory != NULL;
    for (unsigned i = 0; i < 2 && ok; ++i) {
        mem[i] = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task,
            kIODirectionInOut, (vm_size_t)bytes, page);
        ok = mem[i] != NULL && mem[i]->prepare() == kIOReturnSuccess;
        held[i] = ok;
    }
    if (ok)
        ok = cybert_dma_inventory_pair(cybert_dma_query_page, mem[0], mem[1],
            bytes, page, inventory, count * 2u) == 0;
    for (unsigned i = 0; i < 2 && ok; ++i)
        ok = cybert_dma_segments(mem[i], inventory + i * count, count, page, &segments[i]);
    if (ok) {
        volatile uint8_t *a = (volatile uint8_t *)mem[0]->getBytesNoCopy();
        volatile uint8_t *b = (volatile uint8_t *)mem[1]->getBytesNoCopy();
        ok = a != NULL && b != NULL && a != b;
        if (ok) {
            for (uint64_t off = 0; off < bytes; off += page) {
                a[off] = 0x35;
                b[off] = 0xca;
            }
            for (uint64_t off = 0; off < bytes; off += page)
                if (a[off] != 0x35 || b[off] != 0xca) { ok = false; break; }
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (held[i] && mem[i]->complete() != kIOReturnSuccess) ok = false;
        if (mem[i] != NULL) mem[i]->release();
    }
    if (inventory != NULL) IOFree(inventory, inventory_bytes);
    if (ok) {
        IOLog("CYBERT DMA ALLOC OK buffers=2 page=%u pages_each=%u bytes_each=%llu unmapped=1\n",
            page, count, (unsigned long long)bytes);
        IOLog("CYBERT DMA SEGMENTS OK front=%u back=%u pages_each=%u unmapped=1\n",
            segments[0], segments[1], count);
    } else
        IOLog("CYBERT DMA ALLOC FAIL allocation-or-inventory\n");
}
