/*
 * mt6897_spmi_mmio.h — Real MMIO SPMI-PMIF driver + MT6685 RTC helper for MT6897.
 *
 * Base address: 0x1cc04000 (confirmed from cybert base DTB in vendor_boot.img:
 * mt6685_rtc under SPMI 0x1cc04000, docs/CYBERT-WIRING.md).
 *
 * Register offsets are parameterized via struct mt6897_spmi_layout following
 * the MediaTek PMIF-SPMI software-interface channel layout (SWINF_ACC /
 * SWINF_WDATA / SWINF_RDATA / SWINF_STA / SWINF_VLD_CLR) and MUST be
 * cross-checked against spmi-mtk-pmif / MT6897 vendor source before hardware use.
 *
 * Built for AArch64 and verified against mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_SPMI_MMIO_H
#define MT6897_SPMI_MMIO_H

#include <stdint.h>

#define MT6897_SPMI_PMIF_BASE   0x1cc04000u

/* SPMI-PMIF opcodes (MediaTek PMIF SWINF_ACC; verified live on Edge 60 Pro MT6897:
 * opc=3 = PMIF_CMD_EXT_REG_LONG -> MT6363 SWCID=0x6340, MT6368 SWCID=0x6830;
 * bit 29 selects read=0 vs write=1) */
#define PMIF_CMD_EXT_READL      0x03u
#define PMIF_CMD_EXT_WRITEL     0x03u

/* SWINF_STA state bits (MediaTek PMIF family) */
#define PMIF_SWINF_FSM_MASK     0x07u
#define PMIF_SWINF_FSM_IDLE     0x00u
#define PMIF_SWINF_FSM_WFVLDCLR 0x06u
#define PMIF_SWINF_VLD_BIT      (1u << 15)

/* MT6685 RTC SPMI slave ID (typical MT6685 SID, verify from live DTB) */
#define MT6685_SPMI_SID_DEFAULT 0x09u

/* Standard MediaTek PMIC RTC time-count register offsets (within RTC block) */
#define MT6685_RTC_TC_SEC       0x000au
#define MT6685_RTC_TC_MIN       0x000cu
#define MT6685_RTC_TC_HOU       0x000eu

struct mt6897_spmi_layout {
    uintptr_t base;          /* PMIF base (0x1cc04000) */
    uint32_t  swinf_acc;     /* SWINF command register offset */
    uint32_t  swinf_wdata;   /* SWINF write-data register offset */
    uint32_t  swinf_rdata;   /* SWINF read-data register offset */
    uint32_t  swinf_vld_clr; /* SWINF valid-clear register offset */
    uint32_t  swinf_sta;     /* SWINF status register offset */
    unsigned  poll_limit;    /* Bounded poll iterations (never hangs) */
};

extern const struct mt6897_spmi_layout mt6897_spmi_default_layout;

int mt6897_spmi_read8(const struct mt6897_spmi_layout *l, uint8_t sid,
                      uint16_t addr, uint8_t *out_val);
int mt6897_spmi_write8(const struct mt6897_spmi_layout *l, uint8_t sid,
                       uint16_t addr, uint8_t val);

/* Read MT6685 RTC seconds/minutes/hours over SPMI (returns 0 on success). */
int mt6685_rtc_read_hms(const struct mt6897_spmi_layout *l, uint8_t sid,
                        uint16_t rtc_base, uint8_t *h, uint8_t *m, uint8_t *s);

#endif /* MT6897_SPMI_MMIO_H */
