#include "mt6897_pmic_model.h"
#include <string.h>
void mt6897_pmic_model_reset(struct mt6897_pmic_model *m){ memset(m,0,sizeof(*m)); m->battery_percent=-1; }
int mt6897_pmic_model_write(struct mt6897_pmic_model *m, unsigned slave, unsigned reg, uint8_t v){
    if(slave>=MT6897_SPMI_SLAVES || reg>=256) return -1;
    m->regs[slave][reg]=v; return 0;
}
int mt6897_pmic_model_read(struct mt6897_pmic_model *m, unsigned slave, unsigned reg){
    if(slave>=MT6897_SPMI_SLAVES || reg>=256) return -1;
    return m->regs[slave][reg];
}
int cybert_battery_percent_model(struct mt6897_pmic_model *m){
    if(m->battery_percent<0 || m->battery_percent>100) return -1;
    return m->battery_percent;
}
