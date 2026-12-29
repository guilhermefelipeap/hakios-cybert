#include "../mt6897_power_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(mt6897_cpufreq_model_ok(0,1700)==0);
    assert(mt6897_cpufreq_model_ok(0,2400)==-1);
    assert(mt6897_cpufreq_model_ok(7,2500)==0);
    assert(mt6897_cpufreq_model_ok(8,1000)==-1);
    assert(mt6897_thermal_model_ok(45)==0);
    assert(mt6897_thermal_model_ok(120)==-1);
    printf("power model: all tests passed\n");
    return 0;
}
