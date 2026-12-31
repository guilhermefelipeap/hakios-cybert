/* Offline audit of a trusted boot-time DTB. No device access. */
#include <stdio.h>
#include <inttypes.h>
#include "../payload/fbdiag/fdt_mini.h"
#include "../loader/mt6897/memory_map.h"

static unsigned char blob[16 << 20];
int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: audit_dtb board.dtb\n");
        return 2;
    }
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) {
        perror(argv[1]);
        return 2;
    }
    size_t n = fread(blob, 1, sizeof(blob), fp);
    int error = ferror(fp) || fgetc(fp) != EOF;
    fclose(fp);
    uint32_t total = 0;
    for (int i = 4; i < 8; ++i)
        total = (total << 8) | blob[i];
    struct fdt_summary s;
    if (error || total > n || total < 40 || fdt_mini_parse(blob, &s) || !s.memory.found) {
        fprintf(stderr, "invalid DTB or missing first DRAM bank\n");
        return 1;
    }
    printf("DRAM base=%#" PRIx64 " size=%#" PRIx64 "\n", s.memory.base, s.memory.size);
    for (unsigned i = 0; i < s.reserved.count; ++i)
        printf("reserved[%u] [%#" PRIx64 ", %#" PRIx64 ")\n", i,
               s.reserved.ranges[i].start, s.reserved.ranges[i].end);
    efi_memory_descriptor map[CYBERT_MAP_MAX];
    int count = cybert_map(map, s.memory.base, s.memory.size, 0x90000000ULL,
                           s.fb.base, s.fb.size, s.pstore.base, s.pstore.size,
                           (struct cybert_range){0,0}, &s.reserved);
    int pe = fdt_can_stage(&s, 0x50000000, 0x2000000);
    int xnup = fdt_can_stage(&s, 0xf0000000, 0x4000000);
    printf("Cybert profile: incomplete=%u PE=%d XNUP=%d descriptors=%d\n",
           s.reserved.incomplete, pe, xnup, count);
    for (int i = 0; i < count; ++i)
        if (map[i].type == EFI_CONVENTIONAL_MEM)
            printf("free [%#" PRIx64 ", %#" PRIx64 ")\n", map[i].phys_start,
                   map[i].phys_start + (map[i].pages << 12));
    return !count || !pe || !xnup;
}
