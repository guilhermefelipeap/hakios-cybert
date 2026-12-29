/*
 * cybert display skeleton.
 *
 * Panel 2712x1220 pOLED, multi-source (vendor DT): CSOT
 * NT37706 or Tianma VT D6126A; exact unit variant unknown.
 * SoC blocks (mt6897.dts): dsi0 0x1400d000,
 * disp-ovl0 0x14402000 -- the same OVL base the TB375FC
 * precedent flipped its GOP framebuffer through.
 *
 * Plan: framebuffer first (loader/GOP style, no DSI mode
 * set), panel init only with live-DT timings.
 * NOT RUN ON A PHONE.
 */
#ifndef CYBERT_DISPLAY_H
#define CYBERT_DISPLAY_H

#include <stdint.h>

#define MT6897_DSI0_BASE 0x1400d000u
#define MT6897_OVL0_BASE 0x14402000u
#define CYBERT_PANEL_WIDTH  2712
#define CYBERT_PANEL_HEIGHT 1220

enum cybert_panel { CYBERT_PANEL_UNKNOWN = 0,
                    CYBERT_PANEL_CSOT_NT37706,
                    CYBERT_PANEL_TIANMA_VT_D6126A };

int cybert_display_flip(uint32_t fb_addr); /* OVL flip, TB375FC-style */
int cybert_backlight_set(unsigned percent);

#endif
