/* Host-side buttons/RTC model. Buttons via MT6363 PMIC
 * keys + gpio-keys; RTC mt6685_rtc on SPMI 0x1cc04000.
 * NOT RUN ON A PHONE. */
#ifndef CYBERT_BUTTONS_RTC_MODEL_H
#define CYBERT_BUTTONS_RTC_MODEL_H
#include <stdint.h>
enum cybert_button { CYBERT_BTN_POWER=0, CYBERT_BTN_VOL_UP=1, CYBERT_BTN_VOL_DOWN=2 };
int cybert_button_model_ok(int button);
int cybert_rtc_model_time_ok(unsigned hour, unsigned min, unsigned sec);
#endif
