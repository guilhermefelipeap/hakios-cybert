/*
 * uefi_shim.c — Minimal freestanding UEFI 2.x shim for HakiOS XNULOADER v3.
 *
 * Implements the exact subset of UEFI Boot Services, Runtime Services, GOP,
 * ConOut, MemoryMap, and FDT ConfigurationTable required by arch/arm64/boot/loader.efi.
 */
#include "uefi_shim.h"
#include "../../drivers/mt6897_psci.h"
#include "../../drivers/mt6897_timer.h"
#include "../../drivers/mt6897_toprgu.h"

#define EFI_SUCCESS           0ULL
#define EFI_ERROR_BIT         0x8000000000000000ULL
#define EFI_INVALID_PARAMETER (EFI_ERROR_BIT | 2ULL)
#define EFI_UNSUPPORTED       (EFI_ERROR_BIT | 3ULL)
#define EFI_BUFFER_TOO_SMALL  (EFI_ERROR_BIT | 5ULL)
#define EFI_OUT_OF_RESOURCES  (EFI_ERROR_BIT | 9ULL)
#define EFI_NOT_FOUND         (EFI_ERROR_BIT | 14ULL)

#define EFI_CONVENTIONAL_MEM  7u
#define EFI_LOADER_DATA       2u
#define EFI_RUNTIME_MMIO      11u
#define EFI_RESERVED_MEM      0u
#define EFI_MEMORY_WB         0x0000000000000008ULL
#define EFI_MEMORY_WC         0x0000000000000002ULL
#define EFI_MEMORY_UC         0x0000000000000001ULL

typedef uint64_t efi_status;
typedef void *efi_handle;
typedef uint16_t char16;

typedef struct {
    uint32_t a;
    uint16_t b;
    uint16_t c;
    uint8_t  d[8];
} efi_guid;

typedef struct {
    uint64_t signature;
    uint32_t revision;
    uint32_t header_size;
    uint32_t crc32;
    uint32_t reserved;
} efi_table_header;

typedef struct efi_text_output {
    void *reset;
    efi_status (*output_string)(struct efi_text_output *self, const char16 *str);
    efi_status (*test_string)(struct efi_text_output *self, const char16 *str);
    efi_status (*query_mode)(struct efi_text_output *self, uint64_t mode, uint64_t *cols, uint64_t *rows);
    efi_status (*set_mode)(struct efi_text_output *self, uint64_t mode);
    efi_status (*set_attribute)(struct efi_text_output *self, uint64_t attr);
    efi_status (*clear_screen)(struct efi_text_output *self);
    efi_status (*set_cursor_position)(struct efi_text_output *self, uint64_t col, uint64_t row);
    efi_status (*enable_cursor)(struct efi_text_output *self, uint8_t visible);
    void *mode;
} efi_text_output;

typedef struct {
    uint32_t type;
    uint32_t pad;
    uint64_t phys_start;
    uint64_t virt_start;
    uint64_t pages;
    uint64_t attribute;
} efi_memory_descriptor;

typedef struct {
    efi_table_header hdr;
    void *raise_tpl, *restore_tpl;
    efi_status (*allocate_pages)(int type, int mem_type, uint64_t pages, uint64_t *addr);
    efi_status (*free_pages)(uint64_t addr, uint64_t pages);
    efi_status (*get_memory_map)(uint64_t *size, void *map, uint64_t *key, uint64_t *desc_size, uint32_t *desc_ver);
    efi_status (*allocate_pool)(int type, uint64_t size, void **buf);
    efi_status (*free_pool)(void *buf);
    efi_status (*create_event)(uint32_t type, uint64_t tpl, void *notify, void *ctx, void **event);
    void *set_timer, *wait_for_event;
    efi_status (*signal_event)(void *event);
    efi_status (*close_event)(void *event);
    efi_status (*check_event)(void *event);
    void *install_protocol_interface, *reinstall_protocol_interface, *uninstall_protocol_interface;
    efi_status (*handle_protocol)(efi_handle h, const efi_guid *guid, void **iface);
    void *reserved, *register_protocol_notify, *locate_handle, *locate_device_path, *install_configuration_table;
    void *load_image, *start_image, *exit, *unload_image;
    efi_status (*exit_boot_services)(efi_handle image, uint64_t map_key);
    void *get_next_monotonic_count;
    efi_status (*stall)(uint64_t microseconds);
    efi_status (*set_watchdog_timer)(uint64_t timeout, uint64_t code, uint64_t size, char16 *data);
    void *connect_controller, *disconnect_controller, *open_protocol, *close_protocol, *open_protocol_information;
    void *protocols_per_handle;
    efi_status (*locate_handle_buffer)(int type, const efi_guid *guid, void *key, uint64_t *count, efi_handle **buf);
    efi_status (*locate_protocol)(const efi_guid *guid, void *registration, void **iface);
    void *install_multiple_protocol_interfaces, *uninstall_multiple_protocol_interfaces;
    void *calculate_crc32, *copy_mem, *set_mem;
    efi_status (*create_event_ex)(uint32_t type, uint64_t tpl, void *notify,
                                  const void *ctx, const efi_guid *group, void **event);
} efi_boot_services;

typedef struct {
    efi_table_header hdr;
    efi_status (*get_time)(void *time, void *caps);
    void *set_time, *get_wakeup_time, *set_wakeup_time;
    void *set_virtual_address_map, *convert_pointer;
    void *get_variable, *get_next_variable_name, *set_variable;
    void *get_next_high_mono_count;
    void (*reset_system)(int type, efi_status status, uint64_t size, void *data);
} efi_runtime_services;

typedef struct {
    efi_guid guid;
    void *table;
} efi_config_table;

typedef struct {
    efi_table_header hdr;
    char16 *vendor;
    uint32_t revision;
    uint32_t pad;
    efi_handle con_in_handle;
    void *con_in;
    efi_handle con_out_handle;
    efi_text_output *con_out;
    efi_handle stderr_handle;
    efi_text_output *std_err;
    efi_runtime_services *rt;
    efi_boot_services *bs;
    uint64_t nr_tables;
    efi_config_table *tables;
} efi_system_table;

typedef struct {
    uint32_t version, width, height, pixel_format;
    uint32_t pixel_mask[4];
    uint32_t pixels_per_scanline;
} efi_gop_mode_info;

typedef struct {
    uint32_t max_mode, mode;
    efi_gop_mode_info *info;
    uint64_t info_size;
    uint64_t fb_base;
    uint64_t fb_size;
} efi_gop_mode;

typedef struct efi_gop {
    efi_status (*query_mode)(struct efi_gop *self, uint32_t mode, uint64_t *info_size, efi_gop_mode_info **info);
    efi_status (*set_mode)(struct efi_gop *self, uint32_t mode);
    void *blt;
    efi_gop_mode *mode;
} efi_gop;

static const efi_guid g_gop_guid =
    { 0x9042a9deu, 0x23dcu, 0x4a38u, { 0x96u, 0xfbu, 0x7au, 0xdeu, 0xd0u, 0x80u, 0x51u, 0x6au } };
static const efi_guid g_fdt_guid =
    { 0xb1b621d5u, 0xf19cu, 0x41a5u, { 0x83u, 0x0bu, 0xd9u, 0x15u, 0x2cu, 0x69u, 0xaau, 0xe0u } };

static struct cybert_uefi_cfg g_cfg;
static uint64_t g_alloc_cur;
static uint64_t g_stall_total_us;
static uint64_t g_map_key = 1u;

static efi_gop_mode_info g_gop_info;
static efi_gop_mode g_gop_mode;
static efi_gop g_gop;
static efi_text_output g_con_out;
static efi_boot_services g_bs;
static efi_runtime_services g_rt;
static efi_config_table g_cfg_tables[1];
static efi_system_table g_st;
static char16 g_vendor[] = { 'H','a','k','i','O','S','-','C','y','b','e','r','t',0 };

static int guid_eq(const efi_guid *a, const efi_guid *b)
{
    if (!a || !b)
        return 0;
    if (a->a != b->a || a->b != b->b || a->c != b->c)
        return 0;
    for (int i = 0; i < 8; i++)
        if (a->d[i] != b->d[i])
            return 0;
    return 1;
}

static void shim_reset_now(void)
{
    if (g_cfg.use_hvc_psci) {
        mt6897_psci_system_off(MT6897_PSCI_HVC);
    } else {
        mt6897_psci_system_reset(MT6897_PSCI_SMC);
        mt6897_toprgu_swrst(MT6897_TOPRGU_BASE);
    }
    for (;;)
        __asm__ volatile("wfi");
}

static int str_has_substr(const char *hay, const char *needle)
{
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (needle[j] && hay[i + j] == needle[j])
            j++;
        if (!needle[j])
            return 1;
    }
    return 0;
}

static efi_status shim_con_output_string(efi_text_output *self, const char16 *str)
{
    (void)self;
    if (!str)
        return EFI_INVALID_PARAMETER;
    if (!g_cfg.use_hvc_psci)
        mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
    char buf[128];
    size_t n = 0;
    while (*str) {
        uint16_t ch = *str++;
        if (ch == '\r')
            continue;
        buf[n++] = (ch < 128u) ? (char)ch : '?';
        if (n == sizeof(buf) - 1u) {
            buf[n] = '\0';
            if (g_cfg.fb && str_has_substr(buf, "returned")) {
                fb_console_fill_rect(g_cfg.fb, 0U, 140U, g_cfg.fb->width, 2360U, g_cfg.fb->bg_color);
                g_cfg.fb->scale = 3U;
                g_cfg.fb->cursor_x = g_cfg.fb->margin_x;
                g_cfg.fb->cursor_y = 200U;
            }
            if (g_cfg.uart_puts)
                g_cfg.uart_puts(buf);
            if (g_cfg.fb)
                fb_console_puts(g_cfg.fb, buf);
            n = 0;
        }
    }
    if (n > 0) {
        buf[n] = '\0';
        if (g_cfg.fb && str_has_substr(buf, "returned")) {
            fb_console_fill_rect(g_cfg.fb, 0U, 140U, g_cfg.fb->width, 2360U, g_cfg.fb->bg_color);
            g_cfg.fb->cursor_x = g_cfg.fb->margin_x;
            g_cfg.fb->cursor_y = 200U;
        }
        if (g_cfg.uart_puts)
            g_cfg.uart_puts(buf);
        if (g_cfg.fb)
            fb_console_puts(g_cfg.fb, buf);
    }
    return EFI_SUCCESS;
}

static efi_status shim_con_noop_u64(efi_text_output *self, uint64_t a)
{
    (void)self; (void)a;
    return EFI_SUCCESS;
}

static efi_status shim_con_clear(efi_text_output *self)
{
    (void)self;
    return EFI_SUCCESS;
}

static efi_status shim_con_set_cursor(efi_text_output *self, uint64_t c, uint64_t r)
{
    (void)self; (void)c; (void)r;
    return EFI_SUCCESS;
}

static efi_status shim_con_enable_cursor(efi_text_output *self, uint8_t v)
{
    (void)self; (void)v;
    return EFI_SUCCESS;
}

static efi_status shim_allocate_pages(int type, int mem_type, uint64_t pages, uint64_t *addr)
{
    (void)mem_type;
    if (!addr || pages == 0u)
        return EFI_INVALID_PARAMETER;
    uint64_t bytes = pages * 4096ULL;
    if (type == 2 /* AllocateAddress */) {
        if ((*addr & 0xfffULL) != 0ULL)
            return EFI_INVALID_PARAMETER;
        return EFI_SUCCESS;
    }
    uint64_t p = (g_alloc_cur + 0xfffULL) & ~0xfffULL;
    if (p + bytes > g_cfg.alloc_limit)
        return EFI_OUT_OF_RESOURCES;
    g_alloc_cur = p + bytes;
    *addr = p;
    return EFI_SUCCESS;
}

static efi_status shim_free_pages(uint64_t addr, uint64_t pages)
{
    (void)addr; (void)pages;
    return EFI_SUCCESS;
}

static efi_status shim_allocate_pool(int type, uint64_t size, void **buf)
{
    (void)type;
    if (!buf || size == 0u)
        return EFI_INVALID_PARAMETER;
    uint64_t pages = (size + 4095ULL) / 4096ULL;
    uint64_t addr = 0;
    efi_status st = shim_allocate_pages(0, EFI_LOADER_DATA, pages, &addr);
    if (st == EFI_SUCCESS)
        *buf = (void *)(uintptr_t)addr;
    return st;
}

static efi_status shim_free_pool(void *buf)
{
    (void)buf;
    return EFI_SUCCESS;
}

static efi_status shim_get_memory_map(uint64_t *size, void *map, uint64_t *key,
                                      uint64_t *desc_size, uint32_t *desc_ver)
{
    if (!size)
        return EFI_INVALID_PARAMETER;
    if (desc_size)
        *desc_size = sizeof(efi_memory_descriptor);
    if (desc_ver)
        *desc_ver = 1u;

    efi_memory_descriptor descs[6];
    unsigned count = 0;

    uint64_t dram_base = g_cfg.handoff->dram_base ? g_cfg.handoff->dram_base : 0x40000000ULL;
    uint64_t dram_size = g_cfg.handoff->dram_size ? g_cfg.handoff->dram_size : 0x20000000ULL;
    uint64_t dram_end = dram_base + dram_size;

    /* Reserve stage1/FDT/ramoops/EFI shim below 0x58000000 */
    uint64_t usable_start = dram_base + 0x18000000ULL;
    if (usable_start > dram_end)
        usable_start = dram_base;

    if (usable_start > dram_base) {
        descs[count++] = (efi_memory_descriptor){
            EFI_LOADER_DATA, 0, dram_base, dram_base,
            (usable_start - dram_base) / 4096ULL, EFI_MEMORY_WB
        };
    }

    /* Reserve XNUP payload window [0xF0000000, 0xF4000000) and active FB */
    uint64_t payload_base = 0xF0000000ULL;
    uint64_t payload_end  = 0xF4000000ULL;
    uint64_t fb_base = g_cfg.handoff->fb.phys_base;
    uint64_t fb_size = g_cfg.handoff->fb.size ? ((g_cfg.handoff->fb.size + 0xfffULL) & ~0xfffULL) : 0x00d00000ULL;
    uint64_t fb_end  = fb_base + fb_size;

    uint64_t cur = usable_start;
    if (payload_base >= cur && payload_end <= dram_end) {
        if (payload_base > cur) {
            descs[count++] = (efi_memory_descriptor){
                EFI_CONVENTIONAL_MEM, 0, cur, cur,
                (payload_base - cur) / 4096ULL, EFI_MEMORY_WB
            };
        }
        descs[count++] = (efi_memory_descriptor){
            EFI_RESERVED_MEM, 0, payload_base, payload_base,
            (payload_end - payload_base) / 4096ULL, EFI_MEMORY_WB
        };
        cur = payload_end;
    }

    if (fb_base >= cur && fb_end <= dram_end) {
        if (fb_base > cur) {
            descs[count++] = (efi_memory_descriptor){
                EFI_CONVENTIONAL_MEM, 0, cur, cur,
                (fb_base - cur) / 4096ULL, EFI_MEMORY_WB
            };
        }
        descs[count++] = (efi_memory_descriptor){
            EFI_RESERVED_MEM, 0, fb_base, fb_base,
            (fb_end - fb_base) / 4096ULL, EFI_MEMORY_WC
        };
        cur = fb_end;
    }

    if (dram_end > cur) {
        descs[count++] = (efi_memory_descriptor){
            EFI_CONVENTIONAL_MEM, 0, cur, cur,
            (dram_end - cur) / 4096ULL, EFI_MEMORY_WB
        };
    }

    uint64_t need = (uint64_t)count * sizeof(efi_memory_descriptor);
    if (*size < need || !map) {
        *size = need;
        return EFI_BUFFER_TOO_SMALL;
    }

    /* Avoid implicit libc memcpy in freestanding builds */
    efi_memory_descriptor *out = (efi_memory_descriptor *)map;
    for (unsigned i = 0; i < count; i++) {
        out[i].type = descs[i].type;
        out[i].pad = 0u;
        out[i].phys_start = descs[i].phys_start;
        out[i].virt_start = descs[i].virt_start;
        out[i].pages = descs[i].pages;
        out[i].attribute = descs[i].attribute;
    }
    *size = need;
    if (key)
        *key = ++g_map_key;
    return EFI_SUCCESS;
}

static efi_status shim_exit_boot_services(efi_handle image, uint64_t map_key)
{
    (void)image; (void)map_key;
    if (!g_cfg.use_hvc_psci) {
        /* Brief pause so owner can read the loader's kernel/DT/jumping lines */
        mt6897_delay_us(5000000ULL);
    }
    return EFI_SUCCESS;
}

static efi_status shim_stall(uint64_t us)
{
    if (!g_cfg.use_hvc_psci)
        mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
    mt6897_delay_us(us);
    g_stall_total_us += us;
    if (g_cfg.max_stall_us != 0ULL && g_stall_total_us >= g_cfg.max_stall_us) {
        shim_reset_now();
    }
    return EFI_SUCCESS;
}

static efi_status shim_set_watchdog(uint64_t timeout, uint64_t code, uint64_t size, char16 *data)
{
    (void)timeout; (void)code; (void)size; (void)data;
    if (!g_cfg.use_hvc_psci)
        mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
    return EFI_SUCCESS;
}

static efi_status shim_locate_protocol(const efi_guid *guid, void *reg, void **iface)
{
    (void)reg;
    if (!guid || !iface)
        return EFI_INVALID_PARAMETER;
    if (guid_eq(guid, &g_gop_guid) && g_cfg.handoff->fb.phys_base != 0ULL) {
        *iface = &g_gop;
        return EFI_SUCCESS;
    }
    *iface = NULL;
    return EFI_NOT_FOUND;
}

static efi_status shim_locate_handle_buffer(int type, const efi_guid *guid, void *key,
                                            uint64_t *count, efi_handle **buf)
{
    (void)type; (void)guid; (void)key;
    if (count)
        *count = 0;
    if (buf)
        *buf = NULL;
    return EFI_NOT_FOUND;
}

static efi_status shim_handle_protocol(efi_handle h, const efi_guid *guid, void **iface)
{
    (void)h; (void)guid;
    if (iface)
        *iface = NULL;
    return EFI_UNSUPPORTED;
}

static efi_status shim_create_event(uint32_t t, uint64_t tpl, void *n, void *c, void **ev)
{
    (void)t; (void)tpl; (void)n; (void)c;
    if (ev)
        *ev = (void *)0x1ULL;
    return EFI_SUCCESS;
}

static efi_status shim_create_event_ex(uint32_t t, uint64_t tpl, void *n,
                                       const void *c, const efi_guid *g, void **ev)
{
    (void)t; (void)tpl; (void)n; (void)c; (void)g;
    if (ev)
        *ev = (void *)0x1ULL;
    return EFI_SUCCESS;
}

static efi_status shim_event_ok(void *ev)
{
    (void)ev;
    return EFI_SUCCESS;
}

static efi_status shim_get_time(void *t, void *caps)
{
    (void)t; (void)caps;
    return EFI_UNSUPPORTED;
}

static void shim_reset_system(int type, efi_status status, uint64_t size, void *data)
{
    (void)type; (void)status; (void)size; (void)data;
    if (!g_cfg.use_hvc_psci) {
        /* Hold XNU's last screen for 45 s so the owner can read/photograph it */
        mt6897_delay_us(45000000ULL);
    }
    shim_reset_now();
}

static efi_status shim_gop_query_mode(efi_gop *self, uint32_t mode, uint64_t *info_sz, efi_gop_mode_info **info)
{
    (void)self;
    if (mode != 0u || !info_sz || !info)
        return EFI_INVALID_PARAMETER;
    *info_sz = sizeof(g_gop_info);
    *info = &g_gop_info;
    return EFI_SUCCESS;
}

static efi_status shim_gop_set_mode(efi_gop *self, uint32_t mode)
{
    (void)self;
    return (mode == 0u) ? EFI_SUCCESS : EFI_UNSUPPORTED;
}

int cybert_uefi_run_efi(const struct cybert_uefi_cfg *cfg,
                        uint64_t image_base, uint64_t entry_point)
{
    if (!cfg || !cfg->handoff || entry_point == 0ULL)
        return -1;

    g_cfg.handoff = cfg->handoff;
    g_cfg.fb = cfg->fb;
    g_cfg.uart_puts = cfg->uart_puts;
    g_cfg.alloc_base = cfg->alloc_base;
    g_cfg.alloc_limit = cfg->alloc_limit;
    g_cfg.max_stall_us = cfg->max_stall_us;
    g_cfg.use_hvc_psci = cfg->use_hvc_psci;
    g_alloc_cur = cfg->alloc_base;
    g_stall_total_us = 0ULL;

    /* GOP */
    g_gop_info.version = 0u;
    g_gop_info.width = cfg->handoff->fb.width;
    g_gop_info.height = cfg->handoff->fb.height;
    g_gop_info.pixel_format = 1u; /* PixelBlueGreenRedReserved8BitPerColor */
    g_gop_info.pixels_per_scanline = cfg->handoff->fb.stride_bytes / 4u;

    g_gop_mode.max_mode = 1u;
    g_gop_mode.mode = 0u;
    g_gop_mode.info = &g_gop_info;
    g_gop_mode.info_size = sizeof(g_gop_info);
    g_gop_mode.fb_base = cfg->handoff->fb.phys_base;
    g_gop_mode.fb_size = cfg->handoff->fb.size;

    g_gop.query_mode = shim_gop_query_mode;
    g_gop.set_mode = shim_gop_set_mode;
    g_gop.blt = NULL;
    g_gop.mode = &g_gop_mode;

    /* ConOut */
    g_con_out.output_string = shim_con_output_string;
    g_con_out.set_mode = shim_con_noop_u64;
    g_con_out.set_attribute = shim_con_noop_u64;
    g_con_out.clear_screen = shim_con_clear;
    g_con_out.set_cursor_position = shim_con_set_cursor;
    g_con_out.enable_cursor = shim_con_enable_cursor;

    /* Boot Services */
    g_bs.hdr.signature = 0x56524553544f4f42ULL; /* "BOOTSERV" */
    g_bs.hdr.revision = 0x00020064u;
    g_bs.hdr.header_size = sizeof(g_bs);
    g_bs.allocate_pages = shim_allocate_pages;
    g_bs.free_pages = shim_free_pages;
    g_bs.get_memory_map = shim_get_memory_map;
    g_bs.allocate_pool = shim_allocate_pool;
    g_bs.free_pool = shim_free_pool;
    g_bs.create_event = shim_create_event;
    g_bs.signal_event = shim_event_ok;
    g_bs.close_event = shim_event_ok;
    g_bs.check_event = shim_event_ok;
    g_bs.handle_protocol = shim_handle_protocol;
    g_bs.exit_boot_services = shim_exit_boot_services;
    g_bs.stall = shim_stall;
    g_bs.set_watchdog_timer = shim_set_watchdog;
    g_bs.locate_handle_buffer = shim_locate_handle_buffer;
    g_bs.locate_protocol = shim_locate_protocol;
    g_bs.create_event_ex = shim_create_event_ex;

    /* Runtime Services */
    g_rt.hdr.signature = 0x56524553544e5552ULL; /* "RUNTSERV" */
    g_rt.hdr.revision = 0x00020064u;
    g_rt.hdr.header_size = sizeof(g_rt);
    g_rt.get_time = shim_get_time;
    g_rt.reset_system = shim_reset_system;

    /* Configuration Tables (FDT) */
    g_cfg_tables[0].guid = g_fdt_guid;
    g_cfg_tables[0].table = (void *)(uintptr_t)cfg->handoff->fdt_pa;

    /* System Table */
    g_st.hdr.signature = 0x5453595320494249ULL; /* "IBI SYST" */
    g_st.hdr.revision = 0x00020064u;
    g_st.hdr.header_size = sizeof(g_st);
    g_st.vendor = g_vendor;
    g_st.revision = 0x00010000u;
    g_st.con_out = &g_con_out;
    g_st.std_err = &g_con_out;
    g_st.rt = &g_rt;
    g_st.bs = &g_bs;
    g_st.nr_tables = cfg->handoff->fdt_pa ? 1u : 0u;
    g_st.tables = g_cfg_tables;

    typedef efi_status (*efi_entry_fn)(efi_handle, efi_system_table *);
    efi_entry_fn fn = (efi_entry_fn)(uintptr_t)entry_point;
    (void)fn((efi_handle)(uintptr_t)image_base, &g_st);
    return 0;
}
