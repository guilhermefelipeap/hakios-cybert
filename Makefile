# Root Makefile for hakios-cybert (off-device build, tests, verification, QEMU).
# Run in Linux / WSL2 with clang, lld, llvm, python3, qemu-system-aarch64.

.PHONY: all test build verify qemu clean

all: test build verify qemu

test:
	sh drivers/tests/run-all.sh
	clang -Wall -Wextra -Werror -DMT6897_MMIO_MOCK=1 -DMT6897_TIMER_MOCK=1 \
		-o /tmp/t_board_init \
		kernel/cybert/tests/test_board_init.c \
		kernel/cybert/cybert_board_init.c \
		uefi/cybert/Library/PlatformMemoryMapLib/PlatformMemoryMapLib.c \
		drivers/mt6897_toprgu.c \
		drivers/mt6897_gicv3.c \
		drivers/mt6897_timer.c \
		drivers/mt6897_lvts.c \
		drivers/mt6897_ovl.c \
		drivers/mt6897_spmi_mmio.c \
		drivers/mt6897_pmic_mmio.c \
		drivers/mt6897_ufshci_ro.c \
		drivers/mt6897_mali_csf.c
	/tmp/t_board_init
	clang -Wall -Wextra -Werror -o /tmp/t_fbdiag \
		payload/fbdiag/tests/test_fbdiag_host.c \
		payload/fbdiag/fdt_mini.c \
		payload/fbdiag/fb_console.c
	/tmp/t_fbdiag
	python3 payload/fbdiag/tests/test_avb_footer.py

build:
	sh payload/fbdiag/build.sh
	sh payload/fbdiag/build.sh --qemu
	sh loader/mt6897/build.sh
	sh loader/mt6897/build.sh --qemu

verify: build
	python3 tools/verify_boot_image.py payload/fbdiag/build/boot_fbdiag.img
	python3 tools/verify_boot_image.py --require-avb payload/fbdiag/build/boot_fbdiag_avb.img
	python3 tools/verify_boot_image.py loader/mt6897/build/boot_stage1.img

qemu: build
	timeout 20 qemu-system-aarch64 \
		-machine virt,gic-version=3 -cpu cortex-a76 -m 512M \
		-display none -monitor none -serial stdio -no-reboot \
		-semihosting-config enable=on,target=native \
		-kernel payload/fbdiag/build/Image.qemu \
		-append "cybert_make_qemu=1" </dev/null
	timeout 20 qemu-system-aarch64 \
		-machine virt,gic-version=3 -cpu cortex-a76 -smp 4 -m 512M \
		-display none -monitor none -serial stdio -no-reboot \
		-kernel loader/mt6897/build/stage1.qemu </dev/null

clean:
	rm -rf payload/fbdiag/build loader/mt6897/build

.PHONY: test-cybert test-stage1-xnu audit-dtb
test-cybert: test
	python3 -B tools/test_cybert_ios27.py
	python3 -B tools/test_qemu_serial.py
	python3 -B tools/test_qemu_resident_probe.py
	python3 -B tools/test_qemu_cpu_id.py
	python3 -B tools/test_stage_ios27_boot_task.py
	python3 -B tools/test_audit_ios27_security.py
	python3 -B tools/test_inspect_ios27_job_signature.py
	python3 -B tools/test_audit_ios27_trustcache.py
	python3 -B tools/test_audit_ios27_kernel_abi.py
	python3 -B tools/test_probe_arm64e_toolchain.py
	python3 -B tools/test_probe_kernel_linker.py
	python3 -B tools/test_audit_cybert_android_readiness.py
	python3 -B tools/test_audit_cybert_live_memory.py
	python3 -B tools/test_audit_cybert_raw_fdt.py
	python3 -B tools/test_audit_cybert_display_fdt.py
	python3 -B tools/test_audit_cybert_display_irqs.py
	python3 -B tools/test_prepare_xnu_dma_alloc_probe.py
	clang++ -Wall -Wextra -Werror -o /tmp/t_dma_alloc_probe kernel/cybert/tests/test_dma_alloc_probe.cpp
	/tmp/t_dma_alloc_probe
	python3 -B tools/test_audit_ios27_apfs_layout.py
	python3 -B tools/test_cybert_guest_compositor.py
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang -O2 -flto -fuse-ld=lld -Wall -Wextra -Werror tools/test_shim_memory.c -o "$$tmp/test-shim"; \
	"$$tmp/test-shim"

CPUS ?= 4
test-stage1-xnu:
	python3 -B tools/test_stage1_xnu.py --cpus $(CPUS)

.PHONY: test-guest-compositor
test-guest-compositor:
	python3 -B tools/test_stage1_xnu.py --compositor --cpus $(CPUS)

audit-dtb:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang -Wall -Wextra -Werror tools/audit_dtb.c payload/fbdiag/fdt_mini.c -o "$$tmp/audit"; \
	"$$tmp/audit" "$(DTB)"

.PHONY: test-panel panel-window panel-preview
test-panel:
	python3 -B tools/test_stage1_xnu.py --panel --cpus $(CPUS)

panel-window:
	python3 -B tools/test_stage1_xnu.py --window --cpus $(CPUS)

panel-preview:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	cp payload/fbdiag/fb_console.c "$$tmp/fb_console.inc"; \
	clang-20 -O2 -Wall -Wextra -Werror -I"$$tmp" -Ipayload/fbdiag tools/panel/test_preview.c -o "$$tmp/preview"; \
	"$$tmp/preview"
	python3 -B tools/panel/build_preview.py

.PHONY: test-goodix-events test-goodix-panel
.PHONY: test-memory-map-ranges
test-cybert: test-memory-map-ranges
test-memory-map-ranges:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		clang -std=c11 -Wall -Wextra -Werror tools/test_memory_map_ranges.c -o "$$tmp/test-map"; \
		"$$tmp/test-map"
test-cybert: test-goodix-events
test-goodix-events:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang -Wall -Wextra -Werror \
		drivers/tests/test_goodix_events.c drivers/cybert_goodix_spi.c \
		drivers/cybert_goodix_events.c -o "$$tmp/events"; \
	"$$tmp/events"

test-goodix-panel: test-goodix-events
	python3 -B tools/test_stage1_xnu.py --goodix --cpus $(CPUS)

.PHONY: test-virtio-ownership test-iomapper-model
test-virtio-ownership:
	python3 -B tools/test_prepare_xnu_virtio_ownership.py
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang -std=c11 -Wall -Wextra -Werror kernel/cybert/tests/test_virtio_ownership.c -o "$$tmp/test"; \
	"$$tmp/test"

test-iomapper-model:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang -std=c11 -Wall -Wextra -Werror kernel/cybert/tests/test_iomapper_model.c -o "$$tmp/test"; \
	"$$tmp/test"
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	clang++ -std=c++17 -Wall -Wextra -Werror kernel/cybert/tests/test_xnu_iomapper.cpp -o "$$tmp/test"; \
	"$$tmp/test"

.PHONY: test-smmuv3-reference-parser
test-smmuv3-reference-parser:
	python3 -B tools/test_smmuv3_reference_parser.py
