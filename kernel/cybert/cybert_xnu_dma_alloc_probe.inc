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
    /* Query interior offsets of each held allocation independently. This is
     * still physical inventory, not an IOVA or device translation. */
    const unsigned unit = 4096;
    for (unsigned i = 0; i < 2 && ok; ++i) {
        for (uint64_t off = 0; off < bytes; off += unit) {
            uint64_t pa = 0, length = 0;
            uint64_t expected = inventory[i * count + off / page] + off % page;
            if (cybert_dma_query_page(mem[i], off, &pa, &length) ||
                pa != expected || length < unit) { ok = false; break; }
        }
    }
    if (ok) {
        volatile uint32_t *a = (volatile uint32_t *)mem[0]->getBytesNoCopy();
        volatile uint32_t *b = (volatile uint32_t *)mem[1]->getBytesNoCopy();
        ok = a != NULL && b != NULL && a != b;
        if (ok) {
            for (uint64_t off = 0; off < bytes; off += unit) {
                a[off / sizeof(*a)] = UINT32_C(0x35000000) + (uint32_t)(off / unit);
                b[off / sizeof(*b)] = UINT32_C(0xca000000) + (uint32_t)(off / unit);
            }
            for (uint64_t off = 0; off < bytes; off += unit)
                if (a[off / sizeof(*a)] != UINT32_C(0x35000000) + (uint32_t)(off / unit) ||
                    b[off / sizeof(*b)] != UINT32_C(0xca000000) + (uint32_t)(off / unit)) {
                    ok = false; break;
                }
        }
    }
#ifdef CYBERT_DIAGNOSTIC_IOMAPPER
    for (unsigned i = 0; i < 2 && ok; ++i)
        ok = cybert_iomapper_probe(mem[i], inventory + i * count, count, page,
            UINT64_C(0x200000000) + i * UINT64_C(0x40000000));
    if (!ok) IOLog("CYBERT IOMAPPER FAIL mapping-or-inventory\n");
#endif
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
        IOLog("CYBERT DMA SUBPAGES OK unit=4096 units_each=%u cpu_rw=1 unmapped=1\n",
            (unsigned)(bytes / unit));
#ifdef CYBERT_DIAGNOSTIC_IOMAPPER
        IOLog("CYBERT IOMAPPER OK maps=2 unmaps=2 unit=4096 units_each=%u nonidentity=1 invalidated=1 global_unchanged=1 device=0\n",
            (unsigned)(bytes / unit));
#endif
    } else
        IOLog("CYBERT DMA ALLOC FAIL allocation-or-inventory\n");
}
