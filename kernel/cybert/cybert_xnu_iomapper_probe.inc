/* Explicit mapper retained by the command; one isolated mapping at a time.
 * No service registration, device, asynchronous work or MMIO. */
static bool cybert_iomapper_probe(IOBufferMemoryDescriptor *mem, const uint64_t *inventory,
    unsigned count, unsigned page, uint64_t base)
{
    const uint64_t bytes = (uint64_t)count * page;
    IOMapper *system = IOMapper::gSystem;
    auto mapper = OSTypeAlloc(CybertDiagnosticIOMapper);
    if (!mapper || !mapper->init() || !mapper->configure(base, bytes, page)) return false;
    auto cmd = IODMACommand::withSpecification(IODMACommand::OutputHost64,
        34, 0, IODMACommand::kMapped, 0, page, mapper);
    if (!cmd) return false;
    bool bound = cmd->setMemoryDescriptor(mem, false) == kIOReturnSuccess;
    bool prepared = bound && cmd->prepare() == kIOReturnSuccess;
    bool ok = prepared && mapper->maps == 1 && mapper->unmaps == 0 && !mapper->empty();
    UInt64 offset = 0;
    while (ok && offset < bytes) {
        UInt64 start = offset;
        UInt32 n = 1;
        IODMACommand::Segment64 seg = {};
        ok = cmd->gen64IOVMSegments(&offset, &seg, &n) == kIOReturnSuccess && n == 1 &&
            seg.fIOVMAddr == base + start && seg.fLength && seg.fLength <= bytes - start &&
            seg.fLength % 4096 == 0 && offset == start + seg.fLength;
        for (uint64_t d = 0; ok && d < seg.fLength; d += 4096) {
            uint64_t at = start + d, iova = base + at;
            uint64_t expected = inventory[at / page] + at % page;
            ok = expected != iova && mapper->mapToPhysicalAddress(iova) == expected &&
                mapper->mapToPhysicalAddress(iova + 4095) == expected + 4095;
        }
    }
    ok = ok && offset == bytes && !mapper->mapToPhysicalAddress(base - 1) &&
        !mapper->mapToPhysicalAddress(base + bytes);
    if (prepared && cmd->complete() != kIOReturnSuccess) ok = false;
    // prepare() can increment fActive even on error; drain it on failure.
    if (cmd->clearMemoryDescriptor(!prepared) != kIOReturnSuccess) ok = false;
    ok = ok && mapper->maps == 1 && mapper->unmaps == 1 && mapper->empty() &&
        IOMapper::gSystem == system;
    for (uint64_t off = 0; ok && off < bytes; off += 4096)
        ok = mapper->mapToPhysicalAddress(base + off) == 0;
    return ok;
}
