/*
 * mt6897_spmi_mmio.c — Real MMIO SPMI-PMIF driver + MT6685 RTC helper for MT6897.
 */
#include "mt6897_spmi_mmio.h"
#include "mt6897_mmio.h"

/*
 * MediaTek MT6897 PMIF SWINF channel 2 offsets — verified live on physical
 * Motorola Edge 60 Pro (2026-12-30, inside XNU): MT6363 (SID 4) and MT6368
 * (SID 5) both answered rc=0 via SWINF2 @ 0x1cc04000 + 0x880.
 */
const struct mt6897_spmi_layout mt6897_spmi_default_layout = {
    .base          = MT6897_SPMI_PMIF_BASE,
    .swinf_acc     = 0x0880u,
    .swinf_wdata   = 0x0884u,
    .swinf_rdata   = 0x0894u,
    .swinf_vld_clr = 0x08a4u,
    .swinf_sta     = 0x08a8u,
    .poll_limit    = 10000u,
};

static int layout_ok(const struct mt6897_spmi_layout *l, uint8_t sid)
{
    return (l != 0 && l->base != 0 && l->poll_limit > 0 && sid < 16u);
}

static int wait_fsm_idle(const struct mt6897_spmi_layout *l)
{
    for (unsigned i = 0; i < l->poll_limit; i++) {
        uint32_t sta = mt6897_mmio_read32(l->base + l->swinf_sta);
        if ((sta & PMIF_SWINF_FSM_MASK) == PMIF_SWINF_FSM_IDLE)
            return 0;
    }
    return -1;
}

static int wait_rdata_valid(const struct mt6897_spmi_layout *l)
{
    for (unsigned i = 0; i < l->poll_limit; i++) {
        uint32_t sta = mt6897_mmio_read32(l->base + l->swinf_sta);
        if ((sta & PMIF_SWINF_FSM_MASK) == PMIF_SWINF_FSM_WFVLDCLR ||
            (sta & PMIF_SWINF_VLD_BIT) != 0u) {
            return 0;
        }
    }
    return -1;
}

/*
 * Encode MediaTek PMIF SWINF_ACC command word:
 *   bits [31:30] = opc (read=0, write=1)
 *   bits [29]    = write flag (1 for write, 0 for read)
 *   bits [27:24] = slave ID (0..15)
 *   bits [19:16] = byte count - 1 (0 for 1 byte)
 *   bits [15:0]  = 16-bit PMIC register address
 */
static uint32_t encode_swinf_cmd(uint32_t is_write, uint8_t sid, uint16_t addr)
{
    uint32_t opc = is_write ? PMIF_CMD_EXT_WRITEL : PMIF_CMD_EXT_READL;
    return (opc << 30) |
           ((is_write & 1u) << 29) |
           (((uint32_t)sid & 0xfu) << 24) |
           (uint32_t)addr;
}

int mt6897_spmi_read8(const struct mt6897_spmi_layout *l, uint8_t sid,
                      uint16_t addr, uint8_t *out_val)
{
    if (!layout_ok(l, sid) || out_val == 0)
        return -1;
    if (wait_fsm_idle(l) != 0)
        return -1;

    uint32_t cmd = encode_swinf_cmd(0u, sid, addr);
    mt6897_mmio_write32(l->base + l->swinf_acc, cmd);
    mt6897_mmio_barrier();

    if (wait_rdata_valid(l) != 0)
        return -1;

    uint32_t data = mt6897_mmio_read32(l->base + l->swinf_rdata);
    mt6897_mmio_write32(l->base + l->swinf_vld_clr, 1u);
    mt6897_mmio_barrier();

    *out_val = (uint8_t)(data & 0xffu);
    return 0;
}

int mt6897_spmi_write8(const struct mt6897_spmi_layout *l, uint8_t sid,
                       uint16_t addr, uint8_t val)
{
    if (!layout_ok(l, sid))
        return -1;
    if (wait_fsm_idle(l) != 0)
        return -1;

    mt6897_mmio_write32(l->base + l->swinf_wdata, (uint32_t)val);
    uint32_t cmd = encode_swinf_cmd(1u, sid, addr);
    mt6897_mmio_write32(l->base + l->swinf_acc, cmd);
    mt6897_mmio_barrier();
    return 0;
}

int mt6685_rtc_read_hms(const struct mt6897_spmi_layout *l, uint8_t sid,
                        uint16_t rtc_base, uint8_t *h, uint8_t *m, uint8_t *s)
{
    if (!h || !m || !s)
        return -1;

    uint8_t rh = 0, rm = 0, rs = 0;
    if (mt6897_spmi_read8(l, sid, (uint16_t)(rtc_base + MT6685_RTC_TC_HOU), &rh) != 0)
        return -1;
    if (mt6897_spmi_read8(l, sid, (uint16_t)(rtc_base + MT6685_RTC_TC_MIN), &rm) != 0)
        return -1;
    if (mt6897_spmi_read8(l, sid, (uint16_t)(rtc_base + MT6685_RTC_TC_SEC), &rs) != 0)
        return -1;

    *h = rh & 0x1fu;
    *m = rm & 0x3fu;
    *s = rs & 0x3fu;
    return 0;
}
