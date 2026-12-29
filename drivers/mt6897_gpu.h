/*
 * MT6897 GPU skeleton. Mali-G615 MC6, Valhall/CSF: power
 * and DVFS via GPUEB, CSF firmware, Mesa PanVK + Metal
 * plug-in, as proven on the same-SoC TB375FC precedent
 * (820 MHz fixed, home screen ~60 fps). Bifrost references
 * (Mali-G72/G52) do not transfer directly.
 * NOT RUN ON A PHONE.
 */
#ifndef MT6897_GPU_H
#define MT6897_GPU_H
#include <stdint.h>
int mt6897_gpu_power_on(void);
int mt6897_gpu_set_clock_mhz(unsigned mhz);
#endif
