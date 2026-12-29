#include "mt6897_power_model.h"
int mt6897_cpufreq_model_ok(unsigned core, unsigned mhz){
    if(core>7) return -1;
    if(core<4) return (mhz>=300 && mhz<=1700)?0:-1;
    return (mhz>=300 && mhz<=2500)?0:-1;
}
int mt6897_thermal_model_ok(int t){ return (t>=-20 && t<=95)?0:-1; }
