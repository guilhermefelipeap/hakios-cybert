/* Host-side clocks/power model. 8 cores (4xA510 + 4xA715),
 * cpufreq steps from the same-SoC precedent
 * (1.7/2.4/2.5 GHz), thermal guard. NOT RUN ON A PHONE. */
#ifndef MT6897_POWER_MODEL_H
#define MT6897_POWER_MODEL_H
#include <stdint.h>
int mt6897_cpufreq_model_ok(unsigned core, unsigned mhz);
int mt6897_thermal_model_ok(int temp_c);
#endif
