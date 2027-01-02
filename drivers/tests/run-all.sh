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
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_toprgu_mmio tests/test_toprgu_mmio.c mt6897_toprgu.c && /tmp/t_toprgu_mmio
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_gpio_mmio tests/test_gpio_mmio.c mt6897_gpio_mmio.c && /tmp/t_gpio_mmio
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_spmi_mmio tests/test_spmi_mmio.c mt6897_spmi_mmio.c && /tmp/t_spmi_mmio
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_gicv3_mmio tests/test_gicv3_mmio.c mt6897_gicv3.c cybert_display_topology.c && /tmp/t_gicv3_mmio
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_ufshci_mmio tests/test_ufshci_ro_mmio.c mt6897_ufshci_ro.c && /tmp/t_ufshci_mmio
clang -Wall -Wextra -DMT6897_TIMER_MOCK=1 -o /tmp/t_timer tests/test_timer.c mt6897_timer.c && /tmp/t_timer
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_ovl_mmio tests/test_ovl_mmio.c mt6897_ovl.c && /tmp/t_ovl_mmio
clang -Wall -Wextra -Werror -o /tmp/t_presenter tests/test_presenter.c cybert_presenter.c && /tmp/t_presenter
clang -Wall -Wextra -Werror -o /tmp/t_display_dma tests/test_display_dma.c cybert_display_dma.c cybert_presenter.c && /tmp/t_display_dma
clang -Wall -Wextra -Werror -o /tmp/t_cpu_compositor tests/test_cpu_compositor.c cybert_cpu_compositor.c cybert_presenter.c && /tmp/t_cpu_compositor
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -DMT6897_TIMER_MOCK=1 -o /tmp/t_touch_bringup tests/test_touch_bringup.c cybert_touch_bringup.c mt6897_gpio_mmio.c mt6897_timer.c && /tmp/t_touch_bringup
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_spi_mmio tests/test_spi_mmio.c mt6897_spi_mmio.c && /tmp/t_spi_mmio
clang -Wall -Wextra -o /tmp/t_gpt tests/test_gpt.c cybert_gpt.c && /tmp/t_gpt
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_goodix_spi tests/test_goodix_spi.c cybert_goodix_spi.c mt6897_spi_mmio.c && /tmp/t_goodix_spi
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_pmic_mmio tests/test_pmic_mmio.c mt6897_pmic_mmio.c mt6897_spmi_mmio.c && /tmp/t_pmic_mmio
clang -Wall -Wextra -DMT6897_PSCI_MOCK=1 -o /tmp/t_psci tests/test_psci.c mt6897_psci.c && /tmp/t_psci
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_lvts tests/test_lvts.c mt6897_lvts.c && /tmp/t_lvts
clang -Wall -Wextra -DMT6897_MMIO_MOCK=1 -o /tmp/t_mali_csf tests/test_mali_csf.c mt6897_mali_csf.c && /tmp/t_mali_csf
echo "ALL DRIVER MODEL AND MMIO TESTS PASSED"
