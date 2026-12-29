/* Host-side watchdog model. TOPRGU at 0x1c00a000, MODE
 * 0x2200007d auto-return, as proven on the same-SoC
 * precedent: every test ends by itself back to Android.
 * NOT RUN ON A PHONE. */
#ifndef MT6897_WATCHDOG_MODEL_H
#define MT6897_WATCHDOG_MODEL_H
#include <stdint.h>
#define MT6897_TOPRGU_BASE 0x1c00a000u
#define MT6897_TOPRGU_MODE_AUTO_RETURN 0x2200007du
int mt6897_watchdog_model_timeout_ok(unsigned seconds);
#endif
