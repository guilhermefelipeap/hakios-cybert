/*
 * CybertMemoryMap.h — Confirmed physical memory map for Motorola Edge 60 Pro
 * (cybert, MT6897 / Dimensity 8350 Extreme, 12 GB RAM, 1220x2712 pOLED).
 *
 * Sources:
 *   - Exact A171VVH.36-27 stock base DTB (vendor_boot.img, kept local)
 *   - MT6897 SoC-shared map (TB375FC MT6897_HARDWARE.md)
 *
 * Runtime DRAM banks, ATF/TEE/GZ, ramoops, and active LK framebuffer PA
 * must still be cross-checked from the first live fbdiag run on the device.
 */
#ifndef CYBERT_MEMORY_MAP_H
#define CYBERT_MEMORY_MAP_H

#include <stdint.h>

/* DRAM (12 GB SKU: 0x40000000 .. 0x3_4000_0000) */
#define CYBERT_DRAM_BASE            0x40000000ULL
#define CYBERT_DRAM_SIZE_12GB       0x300000000ULL

/* LK load addresses from vendor_boot.img v4 & live /proc/cmdline (2026-12-30) */
#define CYBERT_LK_KERNEL_PA         0x40000000ULL
#define CYBERT_LK_DTB_PA            0x47c80000ULL
#define CYBERT_RAMOOPS_PA           0x48090000ULL
#define CYBERT_RAMOOPS_SIZE         0x000e0000ULL /* 896 KiB (pmsg 512K + console 256K) */
#define CYBERT_LK_RAMDISK_PA        0x66f00000ULL

/* SoC I/O window (boards/cybert/soc.dtsi) */
#define CYBERT_SOC_IO_BASE          0x0c000000ULL
#define CYBERT_SOC_IO_SIZE          0x12000000ULL

/* Confirmed MT6897 MMIO blocks */
#define CYBERT_GICD_BASE            0x0c400000ULL
#define CYBERT_GICD_SIZE            0x00040000ULL
#define CYBERT_GICR_BASE            0x0c440000ULL
#define CYBERT_GICR_SIZE            0x00200000ULL

#define CYBERT_TOPCKGEN_BASE        0x10000000ULL
#define CYBERT_GPIO_BASE            0x10005000ULL
#define CYBERT_LVTS_BASE            0x10315000ULL

#define CYBERT_UART0_BASE           0x11001000ULL /* NOTE: 0x11002000 is uart1 (gated) */
#define CYBERT_SSUSB_BASE           0x11201000ULL
#define CYBERT_UFSHCI_BASE          0x112b0000ULL

#define CYBERT_MALI_G615_BASE       0x13000000ULL
#define CYBERT_MALI_G615_SIZE       0x00480000ULL
#define CYBERT_GPUEB_BASE           0x13c00000ULL

#define CYBERT_DSI0_BASE            0x1400d000ULL
#define CYBERT_OVL0_BASE            0x14402000ULL
#define CYBERT_OVL1_PIPE_BASE       0x14602000ULL

#define CYBERT_CONNSYS_BASE         0x18000000ULL
#define CYBERT_TOPRGU_BASE          0x1c00a000ULL
#define CYBERT_KEYPAD_BASE          0x1c00e000ULL
#define CYBERT_SPMI_PMIF_BASE       0x1cc04000ULL
#define CYBERT_SYSTIMER_BASE        0x1cc10000ULL

/* Display panel geometry */
#define CYBERT_FB_WIDTH             1220u
#define CYBERT_FB_HEIGHT            2712u
#define CYBERT_FB_BPP               4u

#endif /* CYBERT_MEMORY_MAP_H */
