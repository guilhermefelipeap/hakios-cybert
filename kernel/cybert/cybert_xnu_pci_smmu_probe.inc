/*
 * cybert_xnu_pci_smmu_probe.inc — Phase 3C.2A read-only PCI/ECAM and SMMUv3
 * discovery probe for QEMU virt ARM64e ONLY.
 *
 * ZERO writes to PCI config space. ZERO destructive BAR0 sizing.
 * ZERO writes to SMMUv3 registers. ZERO DMA started.
 */
extern "C" {
vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
void        ml_io_unmap(vm_offset_t addr, vm_size_t sz);
}
#include "cybert_pci_smmu_probe.h"

static void
cybert_pci_smmu_probe(void)
{
    uint32_t enabled = 0;
    if (!PE_parse_boot_argn("pci_smmu_probe", &enabled, sizeof(enabled)) || enabled != 1u) {
        return;
    }

    uint32_t expect_smmu = 0;
    PE_parse_boot_argn("pci_smmu_expect", &expect_smmu, sizeof(expect_smmu));

    /* Map first 1 MiB of ECAM (bus 0, dev 0..31, fn 0..7) read-only inspection.
     * Note: ml_io_map() creates a permanent VM map entry in XNU 12377.121.6;
     * do NOT call ml_io_unmap() or vm_map_delete() will panic at vm_map.c:8065. */
    static vm_offset_t ecam = 0;
    if (!ecam) {
        ecam = ml_io_map(CYBERT_QEMU_ECAM_BASE, 0x00100000u);
    }
    if (!ecam) {
        IOLog("CYBERT PCI FAIL: ml_io_map ECAM failed\n");
        return;
    }

    int found_edu = 0;
    struct cybert_pci_dev_info edu_info;
    memset(&edu_info, 0, sizeof(edu_info));

    for (uint8_t dev = 0; dev < 32u; dev++) {
        uint32_t off = cybert_pci_ecam_offset(0u, dev, 0u, 0x00u);
        uint32_t id_reg = *(volatile uint32_t *)(ecam + off);
        if ((id_reg & 0xffffu) == 0xffffu || (id_reg & 0xffffu) == 0x0000u) {
            continue;
        }
        uint32_t cmd_stat  = *(volatile uint32_t *)(ecam + off + 0x04u);
        uint32_t class_rev = *(volatile uint32_t *)(ecam + off + 0x08u);
        uint32_t hdr_reg   = *(volatile uint32_t *)(ecam + off + 0x0cu);
        uint32_t bar0_raw  = *(volatile uint32_t *)(ecam + off + 0x10u);

        struct cybert_pci_dev_info info;
        if (cybert_pci_decode_hdr(0u, dev, 0u, id_reg, cmd_stat, class_rev, hdr_reg, bar0_raw, &info) != 0) {
            continue;
        }
        if (info.vendor_id == CYBERT_PCI_EDU_VENDOR && info.device_id == CYBERT_PCI_EDU_DEVICE) {
            edu_info = info;
            found_edu = 1;
            break;
        }
    }

    if (!found_edu) {
        IOLog("CYBERT PCI EDU NOT FOUND dma=0 writes=0\n");
        return;
    }

    IOLog("CYBERT PCI EDU OK bdf=00:%02x.0 sid=0x%x vid=0x%04x did=0x%04x cmd=0x%x bme=%d bar0=0x%08x\n",
          edu_info.dev, edu_info.stream_id, edu_info.vendor_id, edu_info.device_id,
          edu_info.command, edu_info.bus_master_en, edu_info.bar0_raw);

    if (!expect_smmu) {
        /* Negative control (iommu=none): do NOT map or read 0x09050000! */
        IOLog("CYBERT SMMUV3 CONTROL REJECTED reason=no-smmuv3-node dma=0 writes=0\n");
        return;
    }

    static vm_offset_t smmu = 0;
    if (!smmu) {
        smmu = ml_io_map(CYBERT_QEMU_SMMUV3_BASE, 0x1000u);
    }
    if (!smmu) {
        IOLog("CYBERT SMMUV3 FAIL: ml_io_map failed dma=0 writes=0\n");
        return;
    }

    uint32_t idr0   = *(volatile uint32_t *)(smmu + CYBERT_SMMU_IDR0);
    uint32_t idr1   = *(volatile uint32_t *)(smmu + CYBERT_SMMU_IDR1);
    uint32_t idr5   = *(volatile uint32_t *)(smmu + CYBERT_SMMU_IDR5);
    uint32_t iidr   = *(volatile uint32_t *)(smmu + CYBERT_SMMU_IIDR);
    uint32_t cr0    = *(volatile uint32_t *)(smmu + CYBERT_SMMU_CR0);
    uint32_t cr0ack = *(volatile uint32_t *)(smmu + CYBERT_SMMU_CR0ACK);

    struct cybert_smmu_caps caps;
    if (cybert_smmu_decode_caps(idr0, idr1, idr5, iidr, cr0, cr0ack, &caps) != 0) {
        IOLog("CYBERT SMMUV3 FAIL: invalid idr0=0x%x dma=0 writes=0\n", idr0);
        return;
    }

    IOLog("CYBERT SMMUV3 CAPS OK base=0x%llx idr0=0x%x idr1=0x%x idr5=0x%x smmuen=%u s1p=%u gran4k=%u dma=0 writes=0\n",
          (unsigned long long)CYBERT_QEMU_SMMUV3_BASE,
          caps.idr0, caps.idr1, caps.idr5,
          caps.smmuen, caps.s1p, caps.gran4k);
}
