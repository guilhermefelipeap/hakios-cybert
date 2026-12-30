/*
 * pe_loader.h — Minimal freestanding PE32+ (AArch64 / 0xAA64) loader.
 *
 * Loads a UEFI PE/COFF application (such as HakiOS XNULOADER v3 loader.efi)
 * into physical RAM, applies IMAGE_REL_BASED_DIR64 base relocations when
 * loaded at a different address than ImageBase, and returns the efi_main
 * entry point address.
 */
#ifndef CYBERT_PE_LOADER_H
#define CYBERT_PE_LOADER_H

#include <stdint.h>
#include <stddef.h>

struct pe_loaded_image {
    uint64_t image_base;
    uint64_t image_size;
    uint64_t entry_point;
};

/*
 * Parse and load a PE32+ AArch64 image from [pe_raw, pe_raw + pe_len) into
 * target_base (must be 4 KiB aligned). If target_base == 0, uses the PE's
 * preferred ImageBase. Returns 0 on success, negative on error.
 */
int pe_load_aarch64(const void *pe_raw, size_t pe_len,
                    uint64_t target_base, struct pe_loaded_image *out);

#endif /* CYBERT_PE_LOADER_H */
