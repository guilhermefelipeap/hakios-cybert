/*
 * cybert audio skeleton. TFA98xx amp on I2C 0x34/0x35,
 * FSA4480 USB-C switch on I2C 0x42 (exact-build dtbo).
 * NOT RUN ON A PHONE.
 */
#ifndef CYBERT_AUDIO_H
#define CYBERT_AUDIO_H
#include <stdint.h>
#define CYBERT_TFA98XX_ADDR_A 0x34
#define CYBERT_TFA98XX_ADDR_B 0x35
#define CYBERT_FSA4480_ADDR   0x42
int cybert_audio_amp_init(void);
int cybert_audio_set_volume(unsigned percent);
#endif
