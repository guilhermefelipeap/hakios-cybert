/* Host-side SPMI/PMIC register model for testing without
 * hardware. NOT RUN ON A PHONE. */
#ifndef MT6897_PMIC_MODEL_H
#define MT6897_PMIC_MODEL_H
#include <stdint.h>
#define MT6897_SPMI_SLAVES 16
#define MT6897_SPMI_REGS 65536
struct mt6897_pmic_model {
    uint8_t regs[MT6897_SPMI_SLAVES][256];
    int battery_percent;
};
void mt6897_pmic_model_reset(struct mt6897_pmic_model *m);
int mt6897_pmic_model_write(struct mt6897_pmic_model *m, unsigned slave, unsigned reg, uint8_t v);
int mt6897_pmic_model_read(struct mt6897_pmic_model *m, unsigned slave, unsigned reg);
int cybert_battery_percent_model(struct mt6897_pmic_model *m);
#endif
