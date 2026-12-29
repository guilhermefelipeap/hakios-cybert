#include "../mt6897_pmic_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct mt6897_pmic_model m; mt6897_pmic_model_reset(&m);
    assert(mt6897_pmic_model_write(&m,1,0x10,0x5a)==0);
    assert(mt6897_pmic_model_read(&m,1,0x10)==0x5a);
    assert(mt6897_pmic_model_write(&m,99,0,1)==-1);
    assert(mt6897_pmic_model_read(&m,1,999)==-1);
    assert(cybert_battery_percent_model(&m)==-1);
    m.battery_percent=87;
    assert(cybert_battery_percent_model(&m)==87);
    m.battery_percent=150;
    assert(cybert_battery_percent_model(&m)==-1);
    printf("pmic model: all tests passed\n");
    return 0;
}
