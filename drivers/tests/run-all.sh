#!/bin/sh
# Build and run every host-side driver model test.
set -e
cd "$(dirname "$0")/.."
clang -Wall -Wextra -o /tmp/t_gpio tests/test_gpio_model.c mt6897_gpio_model.c && /tmp/t_gpio
clang -Wall -Wextra -o /tmp/t_pmic tests/test_pmic_model.c mt6897_pmic_model.c && /tmp/t_pmic
clang -Wall -Wextra -o /tmp/t_disp tests/test_display_model.c cybert_display_model.c && /tmp/t_disp
clang -Wall -Wextra -o /tmp/t_touch tests/test_touch_model.c cybert_touch_model.c && /tmp/t_touch
clang -Wall -Wextra -o /tmp/t_models tests/test_models.c cybert_models.c && /tmp/t_models
clang -Wall -Wextra -o /tmp/t_btn tests/test_buttons_rtc_model.c cybert_buttons_rtc_model.c && /tmp/t_btn
clang -Wall -Wextra -o /tmp/t_power tests/test_power_model.c mt6897_power_model.c && /tmp/t_power
clang -Wall -Wextra -o /tmp/t_wdog tests/test_watchdog_model.c mt6897_watchdog_model.c && /tmp/t_wdog
echo "ALL DRIVER MODEL TESTS PASSED"
