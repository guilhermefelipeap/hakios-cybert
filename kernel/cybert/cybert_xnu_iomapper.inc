/* Private, synchronous QEMU diagnostic mapper. Never attach/start/register it
 * and never submit its synthetic IOVAs to hardware or VirtIO. */
class CybertDiagnosticIOMapper final : public IOMapper {
    OSDeclareDefaultStructors(CybertDiagnosticIOMapper);
    struct cybert_iomapper_table table = {};
    uint64_t *pages = nullptr;
    size_t storageBytes = 0, pageCount = 0;
    unsigned cpuPage = 0;
    uint64_t base = 0, bytes = 0;
    IOMemoryDescriptor *owner = nullptr;
    IODMACommand *command = nullptr;
public:
    unsigned maps = 0, unmaps = 0;
    bool initHardware(IOService *) override { return false; }
    uint64_t getPageSize() const override { return CYBERT_IOMAPPER_UNIT; }
    bool configure(uint64_t iova, uint64_t length, unsigned page) {
        if (pages || (page != 4096 && page != 16384) || !length || length % page ||
            !iova || iova % page || iova >= CYBERT_IOMAPPER_LIMIT ||
            length > CYBERT_IOMAPPER_LIMIT - iova || length > 16u * 1024u * 1024u)
            return false;
        pageCount = (size_t)(length / page);
        table.capacity = (size_t)(length / CYBERT_IOMAPPER_UNIT);
        storageBytes = (pageCount + table.capacity) * sizeof(uint64_t);
        pages = (uint64_t *)IOMalloc(storageBytes);
        if (!pages) return false;
        table.translations = pages + pageCount;
        base = iova; bytes = length; cpuPage = page;
        return true;
    }
    void free() override {
        if (pages) IOFree(pages, storageBytes);
        IOMapper::free();
    }
    IOReturn iovmMapMemory(IOMemoryDescriptor *memory, uint64_t offset, uint64_t length,
        uint32_t options, const IODMAMapSpecification *spec, IODMACommand *dma,
        const IODMAMapPageList *list, uint64_t *address, uint64_t *mappedLength) override {
        const uint32_t allowed = kIODMAMapReadAccess | kIODMAMapWriteAccess | kIODMAMapPageListFullyOccupied;
        if (!pages || owner || !memory || !dma || !spec || !address || !mappedLength ||
            offset || length != bytes || memory->getLength() != bytes ||
            (options & ~allowed) || !(options & kIODMAMapReadAccess) ||
            !(options & kIODMAMapWriteAccess) || spec->device || spec->options ||
            !spec->numAddressBits || spec->numAddressBits > 64 ||
            (spec->numAddressBits < 64 && base + bytes > (UINT64_C(1) << spec->numAddressBits)) ||
            (spec->alignment && ((spec->alignment & (spec->alignment - 1)) || base % spec->alignment)) ||
            (list && (list->pageOffset || list->pageListCount != pageCount || !list->pageList)))
            return kIOReturnBadArgument;
        for (size_t i = 0; i < pageCount; ++i) {
            IOByteCount got = 0;
            pages[i] = memory->getPhysicalSegment(i * (uint64_t)cpuPage, &got, kIOMemoryMapperNone);
            if (got < cpuPage) return kIOReturnBadArgument;
        }
        if (cybert_iomapper_map(&table, base, pages, pageCount, cpuPage)) return kIOReturnBadArgument;
        owner = memory; command = dma; ++maps;
        *address = base; *mappedLength = bytes;
        return kIOReturnSuccess;
    }
    IOReturn iovmUnmapMemory(IOMemoryDescriptor *memory, IODMACommand *dma,
        uint64_t address, uint64_t length) override {
        if (!owner || memory != owner || dma != command || address != base || length != bytes ||
            cybert_iomapper_unmap(&table, table.generation, 1)) return kIOReturnBadArgument;
        owner = nullptr; command = nullptr; ++unmaps;
        return kIOReturnSuccess;
    }
    IOReturn iovmInsert(uint32_t, uint64_t, uint64_t, uint64_t, uint64_t) override {
        return kIOReturnUnsupported;
    }
    uint64_t mapToPhysicalAddress(uint64_t address) override {
        uint64_t physical = 0;
        return cybert_iomapper_lookup(&table, table.generation, address, &physical) ? 0 : physical;
    }
    bool empty() const { return !owner && !command && !table.count; }
};
OSDefineMetaClassAndStructors(CybertDiagnosticIOMapper, IOMapper);
