/*
 * Host mock-MMIO unit tests for mt6897_pmic_mmio.c (MT6363 SID 4 / MT6368 SID 5).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_pmic_mmio.h"
#include "../mt6897_mmio.h"

static uint32_t g_sta = PMIF_SWINF_FSM_IDLE;
static uint32_t g_rdata;
static uint8_t  g_pwrkey_sta = 0u; /* bit 1 = 0 -> pressed */

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    if (addr == l->base + l->swinf_sta)   return g_sta;
    if (addr == l->base + l->swinf_rdata) return g_rdata;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    if (addr == l->base + l->swinf_acc) {
        uint8_t sid = (uint8_t)((val >> 24) & 0xfu);
        uint16_t reg = (uint16_t)(val & 0xffffu);
        if (sid == MT6363_SPMI_SID) {
            if (reg == MT636X_REG_SWCID_L) g_rdata = 0x63u;
            else if (reg == MT636X_REG_SWCID_H) g_rdata = 0x63u;
            else if (reg == MT6363_REG_TOPSTATUS) g_rdata = g_pwrkey_sta;
        } else if (sid == MT6368_SPMI_SID) {
            if (reg == MT636X_REG_SWCID_L) g_rdata = 0x68u;
            else if (reg == MT636X_REG_SWCID_H) g_rdata = 0x63u;
        }
        g_sta = PMIF_SWINF_FSM_WFVLDCLR | PMIF_SWINF_VLD_BIT;
    } else if (addr == l->base + l->swinf_vld_clr) {
        g_sta = PMIF_SWINF_FSM_IDLE;
    }
}

int main(void)
{
    const struct mt6897_spmi_layout *l = &mt6897_spmi_default_layout;
    uint16_t id = 0;

    assert(mt6897_pmic_read_chip_id(l, MT6363_SPMI_SID, &id) == 0);
    assert(id == 0x6363u);

    assert(mt6897_pmic_read_chip_id(l, MT6368_SPMI_SID, &id) == 0);
    assert(id == 0x6368u);

    g_pwrkey_sta = 0u;
    assert(mt6363_pwrkey_pressed(l) == 1);
    g_pwrkey_sta = MT6363_PWRKEY_DEB_BIT;
    assert(mt6363_pwrkey_pressed(l) == 0);

    printf("mt6897_pmic_mmio (MT6363/MT6368) mock tests OK\n");
    return 0;
}
