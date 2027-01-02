/*
 * cybert_pci_smmu_probe.h — Freestanding read-only PCI/ECAM and SMMUv3
 * topology/capability decoder for QEMU virt Phase 3C.2A.
 *
 * Strictly read-only: NEVER writes PCI config registers, NEVER sizes BAR0
 * destructively, NEVER enables Bus Master, NEVER enables SMMUEN or DMA.
 * Not for physical MT6897 hardware.
 */
#ifndef CYBERT_PCI_SMMU_PROBE_H
#define CYBERT_PCI_SMMU_PROBE_H

#include <stdint.h>

#define CYBERT_QEMU_ECAM_BASE    0x4010000000ULL
#define CYBERT_QEMU_ECAM_SIZE    0x0010000000ULL /* 256 MiB, bus 0..255 */
#define CYBERT_QEMU_SMMUV3_BASE  0x0009050000ULL
#define CYBERT_QEMU_SMMUV3_SIZE  0x0000020000ULL /* 128 KiB */

#define CYBERT_PCI_EDU_VENDOR    0x1234u
#define CYBERT_PCI_EDU_DEVICE    0x11e8u

#define CYBERT_PCI_CMD_IO_EN     (1u << 0)
#define CYBERT_PCI_CMD_MEM_EN    (1u << 1)
#define CYBERT_PCI_CMD_BME       (1u << 2)

/* SMMUv3 register offsets (ARM IHI 0070, read-only inspection set) */
#define CYBERT_SMMU_IDR0         0x000u
#define CYBERT_SMMU_IDR1         0x004u
#define CYBERT_SMMU_IIDR         0x018u
#define CYBERT_SMMU_IDR5         0x014u
#define CYBERT_SMMU_CR0          0x020u
#define CYBERT_SMMU_CR0ACK       0x024u

struct cybert_pci_dev_info {
    uint8_t  bus;
    uint8_t  dev;
    uint8_t  fn;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t command;
    uint8_t  class_code;
    uint8_t  subclass;
    uint8_t  header_type;
    uint32_t bar0_raw;
    uint16_t stream_id;
    int      bus_master_en;
    int      mem_space_en;
};

struct cybert_smmu_caps {
    uint32_t idr0;
    uint32_t idr1;
    uint32_t idr5;
    uint32_t iidr;
    uint32_t cr0;
    uint32_t cr0ack;
    uint32_t s2p;
    uint32_t s1p;
    uint32_t ttf;
    uint32_t cohacc;
    uint32_t sidsize;
    uint32_t gran4k;
    uint32_t oas;
    uint32_t smmuen;
};

static inline uint32_t cybert_pci_ecam_offset(uint8_t bus, uint8_t dev, uint8_t fn, uint16_t reg)
{
    return ((uint32_t)bus << 20) | ((uint32_t)(dev & 0x1fu) << 15) |
           ((uint32_t)(fn & 0x7u) << 12) | ((uint32_t)(reg & 0xfffu));
}

/* Matches QEMU virt iommu-map: <0x0 0x800b 0x0 0x10000> (identity RID -> SID). */
static inline uint16_t cybert_pci_bdf_to_sid(uint8_t bus, uint8_t dev, uint8_t fn)
{
    return (uint16_t)(((uint16_t)bus << 8) | ((uint16_t)(dev & 0x1fu) << 3) | (uint16_t)(fn & 0x7u));
}

static inline int cybert_pci_decode_hdr(
    uint8_t bus, uint8_t dev, uint8_t fn,
    uint32_t id_reg, uint32_t cmd_stat_reg, uint32_t class_rev_reg,
    uint32_t hdr_reg, uint32_t bar0_raw,
    struct cybert_pci_dev_info *out)
{
    if (!out)
        return -1;
    uint16_t vid = (uint16_t)(id_reg & 0xffffu);
    uint16_t did = (uint16_t)((id_reg >> 16) & 0xffffu);
    if (vid == 0x0000u || vid == 0xffffu)
        return -1;
    out->bus           = bus;
    out->dev           = dev;
    out->fn            = fn;
    out->vendor_id     = vid;
    out->device_id     = did;
    out->command       = (uint16_t)(cmd_stat_reg & 0xffffu);
    out->class_code    = (uint8_t)((class_rev_reg >> 24) & 0xffu);
    out->subclass      = (uint8_t)((class_rev_reg >> 16) & 0xffu);
    out->header_type   = (uint8_t)((hdr_reg >> 16) & 0x7fu);
    out->bar0_raw      = bar0_raw;
    out->stream_id     = cybert_pci_bdf_to_sid(bus, dev, fn);
    out->bus_master_en = (out->command & CYBERT_PCI_CMD_BME) ? 1 : 0;
    out->mem_space_en  = (out->command & CYBERT_PCI_CMD_MEM_EN) ? 1 : 0;
    return 0;
}

static inline int cybert_pci_is_edu_safe(const struct cybert_pci_dev_info *d)
{
    if (!d)
        return 0;
    if (d->vendor_id != CYBERT_PCI_EDU_VENDOR || d->device_id != CYBERT_PCI_EDU_DEVICE)
        return 0;
    if (d->bus_master_en != 0)
        return 0; /* Phase 3C.2A requires BME disabled */
    return 1;
}

static inline int cybert_smmu_decode_caps(
    uint32_t idr0, uint32_t idr1, uint32_t idr5, uint32_t iidr,
    uint32_t cr0, uint32_t cr0ack,
    struct cybert_smmu_caps *out)
{
    if (!out)
        return -1;
    if (idr0 == 0u || idr0 == 0xffffffffu)
        return -1;
    out->idr0    = idr0;
    out->idr1    = idr1;
    out->idr5    = idr5;
    out->iidr    = iidr;
    out->cr0     = cr0;
    out->cr0ack  = cr0ack;
    out->s2p     = idr0 & 1u;
    out->s1p     = (idr0 >> 1) & 1u;
    out->ttf     = (idr0 >> 2) & 3u;
    out->cohacc  = (idr0 >> 4) & 1u;
    out->sidsize = idr1 & 0x3fu;
    out->gran4k  = (idr5 >> 4) & 1u;
    out->oas     = idr5 & 7u;
    out->smmuen  = cr0 & 1u;
    return 0;
}

static inline int cybert_smmu_caps_safe_idle(const struct cybert_smmu_caps *c)
{
    if (!c)
        return 0;
    if (c->smmuen != 0u)
        return 0; /* Must remain disabled in Phase 3C.2A */
    if (c->s1p == 0u || c->gran4k == 0u)
        return 0;
    return 1;
}

#endif /* CYBERT_PCI_SMMU_PROBE_H */
