/*
 * Host mock-MMIO unit tests for mt6897_spmi_mmio.c and MT6685 RTC helper.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_spmi_mmio.h"
#include "../mt6897_mmio.h"

static uint32_t g_last_acc;
static uint32_t g_last_wdata;
static uint32_t g_vld_cleared;
static uint32_t g_sta = PMIF_SWINF_FSM_IDLE;
static uint32_t g_rdata;
static int g_force_busy;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    if (addr == l->base + l->swinf_sta)
        return g_force_busy ? 0x03u : g_sta;
    if (addr == l->base + l->swinf_rdata)
        return g_rdata;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    if (addr == l->base + l->swinf_wdata) {
        g_last_wdata = val;
    } else if (addr == l->base + l->swinf_acc) {
        g_last_acc = val;
        uint32_t is_write = (val >> 29) & 1u;
        uint16_t reg = (uint16_t)(val & 0xffffu);
        if (!is_write) {
            if (reg == 0x0580u + MT6685_RTC_TC_HOU) g_rdata = 21u;
            else if (reg == 0x0580u + MT6685_RTC_TC_MIN) g_rdata = 35u;
            else if (reg == 0x0580u + MT6685_RTC_TC_SEC) g_rdata = 42u;
            else g_rdata = 0x5au;
            g_sta = PMIF_SWINF_FSM_WFVLDCLR | PMIF_SWINF_VLD_BIT;
        }
    } else if (addr == l->base + l->swinf_vld_clr) {
        g_vld_cleared++;
        g_sta = PMIF_SWINF_FSM_IDLE;
    }
}

int main(void)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    uint8_t v = 0;

    /* Invalid args */
    assert(mt6897_spmi_read8(l, 16, 0x0100, &v) == -1);
    assert(mt6897_spmi_read8(l, 9, 0x0100, 0) == -1);
    assert(mt6897_spmi_write8(0, 9, 0x0100, 0x11) == -1);

    /* Single read verifies command encoding + valid clear */
    g_vld_cleared = 0;
    assert(mt6897_spmi_read8(l, MT6685_SPMI_SID_DEFAULT, 0x0123, &v) == 0);
    assert(v == 0x5au);
    assert(g_vld_cleared == 1);
    assert(((g_last_acc >> 24) & 0xfu) == MT6685_SPMI_SID_DEFAULT);
    assert((g_last_acc & 0xffffu) == 0x0123u);
    assert(((g_last_acc >> 29) & 1u) == 0u);

    /* Single write verifies WDATA + write bit + SID + addr */
    assert(mt6897_spmi_write8(l, 4, 0x0456, 0xab) == 0);
    assert(g_last_wdata == 0xabu);
    assert(((g_last_acc >> 29) & 1u) == 1u);
    assert(((g_last_acc >> 24) & 0xfu) == 4u);
    assert((g_last_acc & 0xffffu) == 0x0456u);

    /* MT6685 RTC H:M:S read */
    uint8_t h = 0, m = 0, s = 0;
    assert(mt6685_rtc_read_hms(l, MT6685_SPMI_SID_DEFAULT, 0x0580, &h, &m, &s) == 0);
    assert(h == 21 && m == 35 && s == 42);

    /* Bounded timeout when PMIF stays busy (never hangs) */
    g_force_busy = 1;
    assert(mt6897_spmi_read8(l, MT6685_SPMI_SID_DEFAULT, 0x0100, &v) == -1);
    g_force_busy = 0;

    printf("mt6897_spmi + mt6685_rtc MMIO mock tests OK\n");
    return 0;
}
