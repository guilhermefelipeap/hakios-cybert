#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "../cybert_dma_page_inventory.h"

/* Mock IOKit only. The real probe is compiled in a separate XNU build. */
using IOByteCount = uint64_t;
using UInt64 = uint64_t;
using UInt32 = uint32_t;
using vm_size_t = size_t;
static constexpr unsigned PAGE_SIZE = 16384;
static constexpr int kIODirectionInOut = 3, kIOReturnSuccess = 0, kIOMemoryMapperNone = 0;
static int kernel_task, allocations, releases, pins, unpins, logs, fail_prepare;
static bool alias_pages, success, wrong_segment, segment_success, subpage_success, wrong_subpage, short_subpage;
static struct hakios_board { const char *name; } test_board = {"qemu-virt"};
static const struct hakios_board *hakios_board() { return &test_board; }
static void *IOMalloc(size_t n) { return std::malloc(n); }
static void IOFree(void *p, size_t) { std::free(p); }
static void IOLog(const char *fmt, ...) {
    ++logs;
    if (strstr(fmt, "ALLOC")) success = strstr(fmt, "ALLOC OK") != nullptr;
    if (strstr(fmt, "SEGMENTS OK")) segment_success = true;
    if (strstr(fmt, "SUBPAGES OK")) subpage_success = true;
}

class IOBufferMemoryDescriptor {
    uint8_t *data;
    uint64_t base, size;
public:
    static IOBufferMemoryDescriptor *inTaskWithOptions(int, int, size_t size, unsigned) {
        auto *m = new IOBufferMemoryDescriptor;
        m->data = (uint8_t *)std::malloc(size);
        m->size = size;
        m->base = 0x10000000 + (alias_pages ? 0u : (unsigned)allocations) * UINT64_C(0x2000000);
        ++allocations;
        if (!m->data) std::abort();
        return m;
    }
    int prepare() { if (fail_prepare == allocations) return -1; ++pins; return 0; }
    int complete() { ++unpins; return 0; }
    void release() { ++releases; std::free(data); delete this; }
    uint64_t getPhysicalSegment(uint64_t off, IOByteCount *got, int) {
        *got = off < size ? PAGE_SIZE - off % PAGE_SIZE : 0;
        if (short_subpage && off % PAGE_SIZE == 4096) *got = 2048;
        return *got ? base + off + ((wrong_subpage && off % PAGE_SIZE == 4096) ? 4096 : 0) : 0;
    }
    void *getBytesNoCopy() { return data; }
};

class IODMACommand {
    IOBufferMemoryDescriptor *mem = nullptr;
    bool held = false;
public:
    enum { kUnmapped = 3, OutputHost64 = 1 };
    struct Segment64 { UInt64 fIOVMAddr, fLength; };
    static std::unique_ptr<IODMACommand> withSpecification(int output, int bits,
        UInt64, int mode, UInt64, unsigned page, void *mapper) {
        assert(output == OutputHost64 && bits == 64 && mode == kUnmapped && page == PAGE_SIZE && !mapper);
        return std::make_unique<IODMACommand>();
    }
    int setMemoryDescriptor(IOBufferMemoryDescriptor *m, bool automatic) { assert(!automatic); mem = m; return 0; }
    int prepare() { held = true; return 0; }
    int gen64IOVMSegments(UInt64 *offset, Segment64 *seg, UInt32 *n) {
        assert(held && *n == 1);
        seg->fIOVMAddr = mem->getPhysicalSegment(*offset, &seg->fLength, 0);
        if (wrong_segment) seg->fIOVMAddr += PAGE_SIZE;
        *offset += seg->fLength;
        return 0;
    }
    int complete() { assert(held); held = false; return 0; }
    int clearMemoryDescriptor(bool automatic) { assert(!automatic && !held); mem = nullptr; return 0; }
    ~IODMACommand() { assert(!held && !mem); }
};

#include "../cybert_xnu_dma_alloc_probe.inc"

int main()
{
    test_board.name = "cybert";
    cybert_dma_alloc_probe();
    assert(allocations == 0 && logs == 0);
    test_board.name = "qemu-virt";
    cybert_dma_alloc_probe();
    assert(success && segment_success && subpage_success && allocations == 2 && releases == 2 && pins == 2 && unpins == 2);
    fail_prepare = 4;
    cybert_dma_alloc_probe();
    assert(!success && allocations == 4 && releases == 4 && pins == 3 && unpins == 3);
    fail_prepare = 0;
    alias_pages = true;
    cybert_dma_alloc_probe();
    assert(!success && allocations == 6 && releases == 6 && pins == 5 && unpins == 5);
    alias_pages = false;
    wrong_segment = true;
    segment_success = false;
    cybert_dma_alloc_probe();
    assert(!success && !segment_success && allocations == 8 && releases == 8 && pins == 7 && unpins == 7);
    wrong_segment = false;
    subpage_success = false;
    wrong_subpage = true;
    cybert_dma_alloc_probe();
    assert(!success && !subpage_success && allocations == 10 && releases == 10 && pins == 9 && unpins == 9);
    wrong_subpage = false;
    short_subpage = true;
    cybert_dma_alloc_probe();
    assert(!success && !subpage_success && allocations == 12 && releases == 12 && pins == 11 && unpins == 11);
    short_subpage = false;
    cybert_dma_alloc_probe();
    assert(success && subpage_success && allocations == 14 && releases == 14 && pins == 13 && unpins == 13);
    std::puts("Cybert XNU DMA allocator probe: QEMU guard + page inventory + cleanup mock OK");
    std::puts("Cybert XNU DMA allocator probe: 4K interior physical offsets + CPU samples mock OK");
}
