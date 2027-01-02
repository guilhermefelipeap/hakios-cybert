// SPDX-License-Identifier: GPL-2.0
/* QEMU-only reference: real PCI EDU DMA through Linux's SMMUv3 DMA domain.
 * No device access outside the disposable virt machine. No XNU code. */
#include <linux/module.h>
#include <linux/pci.h>
#include <linux/dma-mapping.h>
#include <linux/iommu.h>
#include <linux/mm.h>
#include <linux/io.h>
#include <linux/iopoll.h>

#define PREFIX "CYBERT SMMU "
#define BYTES 4096U
#define EDU_SRC 0x80
#define EDU_DST 0x88
#define EDU_COUNT 0x90
#define EDU_CMD 0x98
#define EDU_BUFFER 0x40000
#define EDU_RUN 1U
#define EDU_TO_RAM 2U

static u8 expected(unsigned int i)
{
    return (u8)((i * 29U) ^ (i >> 3) ^ 0x5aU);
}

static int transfer(void __iomem *bar, dma_addr_t from, dma_addr_t to, u32 command)
{
    u32 state;
    /* 32-bit accesses are sufficient: device and DMA API both use 32-bit addresses. */
    writel(lower_32_bits(from), bar + EDU_SRC);
    writel(lower_32_bits(to), bar + EDU_DST);
    writel(BYTES, bar + EDU_COUNT);
    writel(command | EDU_RUN, bar + EDU_CMD);
    return readl_poll_timeout(bar + EDU_CMD, state, !(state & EDU_RUN), 1000, 5000000);
}

static bool translation(struct iommu_domain *domain, dma_addr_t iova, struct page *page)
{
    phys_addr_t phys = page_to_phys(page);
    return iova && iova != phys && !(iova & (BYTES - 1)) &&
        iommu_iova_to_phys(domain, iova) == phys &&
        iommu_iova_to_phys(domain, iova + BYTES - 1) == phys + BYTES - 1;
}

static int cybert_probe(struct pci_dev *pdev, const struct pci_device_id *id)
{
    struct device *dev = &pdev->dev;
    struct iommu_domain *domain = iommu_get_domain_for_dev(dev);
    struct page *src = NULL, *dst = NULL;
    dma_addr_t si = 0, di = 0;
    bool sm = false, dm = false, verified = false;
    void __iomem *bar = NULL;
    unsigned int i;
    int ret;
    (void)id;

    /* Negative-control boot never enables bus mastering or touches the BAR. */
    if (!domain || domain->type != IOMMU_DOMAIN_DMA) {
        pr_info(PREFIX "CONTROL REJECTED reason=no-strict-dma-domain submitted=0\n");
        return -ENODEV;
    }
    if (PAGE_SIZE != BYTES) {
        pr_err(PREFIX "FAIL reason=guest-page-size\n");
        return -EINVAL;
    }
    ret = pci_enable_device_mem(pdev);
    if (ret) goto fail_enable;
    ret = pci_request_region(pdev, 0, "cybert_edu_dma");
    if (ret) goto disable;
    if (pci_resource_len(pdev, 0) < 0x100000) { ret = -ENODEV; goto release; }
    ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
    if (ret) goto release;
    bar = pci_iomap(pdev, 0, 0);
    if (!bar) { ret = -ENOMEM; goto release; }
    if ((readl(bar) & 0xffff) != 0x00ed || (readl(bar + EDU_CMD) & EDU_RUN)) {
        ret = -ENODEV; goto cleanup;
    }
    src = alloc_page(GFP_KERNEL);
    dst = alloc_page(GFP_KERNEL);
    if (!src || !dst) { ret = -ENOMEM; goto cleanup; }
    for (i = 0; i < BYTES; i++) ((u8 *)page_address(src))[i] = expected(i);
    memset(page_address(dst), 0xa5, BYTES);
    si = dma_map_page(dev, src, 0, BYTES, DMA_TO_DEVICE);
    if (dma_mapping_error(dev, si)) { ret = -EIO; goto cleanup; }
    sm = true;
    di = dma_map_page(dev, dst, 0, BYTES, DMA_FROM_DEVICE);
    if (dma_mapping_error(dev, di)) { ret = -EIO; goto cleanup; }
    dm = true;
    if (si == di || !translation(domain, si, src) || !translation(domain, di, dst)) {
        ret = -EINVAL; goto cleanup;
    }
    pr_info(PREFIX "MAP OK pages=2 unit=4096 nonidentity=1 domain=dma\n");
    pr_info(PREFIX "ROUTE sid=0x%x src_iova=0x%llx src_pa=0x%llx dst_iova=0x%llx dst_pa=0x%llx\n",
        (unsigned int)PCI_DEVID(pdev->bus->number, pdev->devfn),
        (unsigned long long)si, (unsigned long long)page_to_phys(src),
        (unsigned long long)di, (unsigned long long)page_to_phys(dst));
    pci_set_master(pdev);
    ret = transfer(bar, si, EDU_BUFFER, 0);
    if (!ret) ret = transfer(bar, EDU_BUFFER, di, EDU_TO_RAM);
    if (ret) {
        /* No completion means no safe unmap/free. Keep ownership until the
         * runner destroys this VM; no further DMA requests or unload. */
        pci_clear_master(pdev);
        pr_err(PREFIX "FAIL reason=timeout quarantined=2\n");
        return 0;
    }
    pci_clear_master(pdev);
    dma_sync_single_for_cpu(dev, di, BYTES, DMA_FROM_DEVICE);
    for (i = 0; i < BYTES; i++) {
        if (((u8 *)page_address(dst))[i] != expected(i)) {
            ret = -EIO; goto cleanup;
        }
    }
    pr_info(PREFIX "TRANSFER OK bytes=4096 operations=2 content_match=1\n");
    verified = true;
cleanup:
    if (dm) dma_unmap_page(dev, di, BYTES, DMA_FROM_DEVICE);
    if (sm) dma_unmap_page(dev, si, BYTES, DMA_TO_DEVICE);
    if ((sm && iommu_iova_to_phys(domain, si)) || (dm && iommu_iova_to_phys(domain, di))) {
        /* Unexpected mapping lifetime: retain both physical pages. */
        pr_err(PREFIX "FAIL reason=stale-translation quarantined=2\n");
        return 0;
    }
    if (dst) __free_page(dst);
    if (src) __free_page(src);
    pci_iounmap(pdev, bar);
release:
    pci_release_region(pdev, 0);
disable:
    pci_disable_device(pdev);
fail_enable:
    if (verified && !ret) {
        pr_info(PREFIX "UNMAP OK pages=2 invalidated=2 freed=2\n");
        return 0;
    }
    pr_err(PREFIX "FAIL reason=probe error=%d\n", ret);
    return ret;
}

static const struct pci_device_id cybert_ids[] = {
    { PCI_DEVICE(0x1234, 0x11e8) }, { }
};
MODULE_DEVICE_TABLE(pci, cybert_ids);
static struct pci_driver cybert_driver = {
    .name = "cybert_edu_dma", .id_table = cybert_ids, .probe = cybert_probe,
};
static int __init cybert_init(void) { return pci_register_driver(&cybert_driver); }
module_init(cybert_init);
/* No exit/unload path: timeout may leave quarantined mappings. Disposable VM only. */
MODULE_LICENSE("GPL");
