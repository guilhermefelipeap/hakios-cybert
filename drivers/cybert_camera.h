/*
 * cybert camera skeleton. MediaTek imgsensor, tele VCM
 * DW9784, flash SGM37864 on I2C 0x63 (exact-build dtbo).
 * Last in the order. NOT RUN ON A PHONE.
 */
#ifndef CYBERT_CAMERA_H
#define CYBERT_CAMERA_H
#include <stdint.h>
#define CYBERT_SGM37864_ADDR 0x63
int cybert_camera_probe(void);
int cybert_flash_set(unsigned percent);
#endif
