#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include "../cybert_iomapper_model.h"

using IOByteCount = uint64_t;
using IOReturn = int;
enum { kIOReturnSuccess, kIOReturnBadArgument, kIOReturnUnsupported,
    kIOMemoryMapperNone = 0, kIODMAMapReadAccess = 1, kIODMAMapWriteAccess = 2,
    kIODMAMapPageListFullyOccupied = 256 };
struct IOService {};
struct IODMACommand {};
struct IODMAMapSpecification { uint64_t alignment; IOService *device; uint32_t options; uint8_t numAddressBits; };
struct IODMAMapPageList { uint32_t pageOffset, pageListCount; const void *pageList; };
struct IOMemoryDescriptor {
    bool alias = false, shortPage = false;
    uint64_t getLength() { return 32768; }
    uint64_t getPhysicalSegment(uint64_t off, IOByteCount *length, int opts) {
        assert(opts == kIOMemoryMapperNone);
        *length = shortPage ? 4096 : 16384;
        return UINT64_C(0x40000000) + (alias ? 0 : off * 2);
    }
};
struct IOMapper {
    virtual ~IOMapper() = default;
    virtual bool initHardware(IOService *) = 0;
    virtual uint64_t getPageSize() const = 0;
    virtual IOReturn iovmMapMemory(IOMemoryDescriptor *, uint64_t, uint64_t, uint32_t,
        const IODMAMapSpecification *, IODMACommand *, const IODMAMapPageList *, uint64_t *, uint64_t *) = 0;
    virtual IOReturn iovmUnmapMemory(IOMemoryDescriptor *, IODMACommand *, uint64_t, uint64_t) = 0;
    virtual IOReturn iovmInsert(uint32_t,uint64_t,uint64_t,uint64_t,uint64_t) = 0;
    virtual uint64_t mapToPhysicalAddress(uint64_t) = 0;
    virtual void free() {}
};
#define OSDeclareDefaultStructors(x) static_assert(true, "mock")
#define OSDefineMetaClassAndStructors(x,y) static_assert(true, "mock")
static void *IOMalloc(size_t n) { return std::malloc(n); }
static void IOFree(void *p, size_t) { std::free(p); }
#include "../cybert_xnu_iomapper.inc"

int main() {
    CybertDiagnosticIOMapper mapper;
    IOMemoryDescriptor mem, other;
    IODMACommand cmd, wrong;
    const uint64_t base = UINT64_C(0x200000000), bytes = 32768;
    IODMAMapSpecification spec{16384, nullptr, 0, 34};
    IODMAMapPageList list{0, 2, &mem};
    uint64_t address = 0, length = 0;
    assert(!mapper.initHardware(nullptr) && mapper.getPageSize() == 4096);
    assert(!mapper.configure(base + 1, bytes, 16384));
    assert(mapper.configure(base, bytes, 16384));
    auto map = [&](uint32_t options = 259) { return mapper.iovmMapMemory(&mem, 0, bytes, options, &spec, &cmd, &list, &address, &length); };
    assert(map(3 | 0x80) == kIOReturnBadArgument);
    spec.numAddressBits = 32;
    assert(map() == kIOReturnBadArgument);
    spec.numAddressBits = 34;
    mem.alias = true;
    assert(map() == kIOReturnBadArgument);
    mem.alias = false; mem.shortPage = true;
    assert(map() == kIOReturnBadArgument);
    mem.shortPage = false;
    assert(mapper.empty() && address == 0 && length == 0);
    assert(map() == kIOReturnSuccess && address == base && length == bytes);
    assert(map() == kIOReturnBadArgument && mapper.maps == 1);
    for (uint64_t i = 0; i < bytes; i += 4096) {
        uint64_t expected = UINT64_C(0x40000000) + (i / 16384) * 32768 + i % 16384;
        assert(mapper.mapToPhysicalAddress(base + i) == expected);
        assert(mapper.mapToPhysicalAddress(base + i + 4095) == expected + 4095);
    }
    assert(!mapper.mapToPhysicalAddress(base - 1) && !mapper.mapToPhysicalAddress(base + bytes));
    assert(mapper.iovmInsert(0, base, 0, 0, bytes) == kIOReturnUnsupported);
    assert(mapper.iovmUnmapMemory(&other, &cmd, base, bytes) == kIOReturnBadArgument);
    assert(mapper.iovmUnmapMemory(&mem, &wrong, base, bytes) == kIOReturnBadArgument);
    assert(mapper.iovmUnmapMemory(&mem, &cmd, base, bytes - 4096) == kIOReturnBadArgument);
    assert(mapper.iovmUnmapMemory(&mem, &cmd, base, bytes) == kIOReturnSuccess);
    assert(mapper.empty() && mapper.unmaps == 1 && !mapper.mapToPhysicalAddress(base));
    assert(mapper.iovmUnmapMemory(&mem, &cmd, base, bytes) == kIOReturnBadArgument);
    assert(map() == kIOReturnSuccess && mapper.maps == 2);
    assert(mapper.iovmUnmapMemory(&mem, &cmd, base, bytes) == kIOReturnSuccess);
    mapper.free();
    std::puts("Cybert explicit IOMapper callbacks: nonidentity, negative checks, exact unmap OK (host mock)");
}
