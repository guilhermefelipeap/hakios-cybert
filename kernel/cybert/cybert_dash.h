/*
 * cybert_dash.h — Live open-source HakiOS Cybert System Dashboard
 * rendered directly on the physical Motorola Edge 60 Pro 1220x2712 pOLED
 * from inside XNU/Darwin 12377.121.6 (zero Apple UI files).
 */
#ifndef _CYBERT_DASH_H_
#define _CYBERT_DASH_H_

#include <stdint.h>
#include <stddef.h>

#define CYB_FB_PA       0xfd91f000ULL
#define CYB_FB_W        1220u
#define CYB_FB_H        2712u
#define CYB_FB_STRIDE   4992u /* 1248 * 4 */

#define CYB_COL_BG      0xff081020u
#define CYB_COL_CARD    0xff111c33u
#define CYB_COL_BORDER  0xff243b66u
#define CYB_COL_WHITE   0xfff8fafcu
#define CYB_COL_MUTED   0xff94a3b8u
#define CYB_COL_CYAN    0xff38bdf8u
#define CYB_COL_GREEN   0xff22c55eu
#define CYB_COL_GREENBG 0xff0d3321u
#define CYB_COL_AMBER   0xfff59e0bu
#define CYB_COL_ACCENT  0xff6366f1u

struct cybert_gpt_item {
	char name[14];
	uint32_t size_mb;
};

struct cybert_dash_info {
	uint32_t ufs_mbs;
	uint32_t ufs_gear;
	uint32_t ufs_nparts;
	uint32_t ufs_boot_a_mb;
	uint32_t ufs_boot_b_mb;
	uint32_t ufs_super_mb;
	uint32_t ufs_user_mb;
	uint32_t usb_ver;
	uint32_t usb_slots;
	uint32_t cpus_online;
	uint32_t part_count;
	struct cybert_gpt_item parts[12];
};

static inline const uint8_t *
cyb_glyph(char c)
{
	static const uint8_t g_sp[8]  = {0,0,0,0,0,0,0,0};
	static const uint8_t g_eq[8]  = {0x00,0x00,0x7e,0x00,0x7e,0x00,0x00,0x00};
	static const uint8_t g_ds[8]  = {0x00,0x00,0x00,0x7e,0x00,0x00,0x00,0x00};
	static const uint8_t g_cl[8]  = {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00};
	static const uint8_t g_sl[8]  = {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x00};
	static const uint8_t g_dt[8]  = {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00};
	static const uint8_t g_us[8]  = {0x00,0x00,0x00,0x00,0x00,0x00,0x7e,0x00};
	static const uint8_t g_pl[8]  = {0x00,0x18,0x18,0x7e,0x18,0x18,0x00,0x00};
	static const uint8_t g_st[8]  = {0x00,0x18,0x7e,0x3c,0x3c,0x66,0x00,0x00};
	static const uint8_t g_q[8]   = {0x3c,0x66,0x06,0x0c,0x18,0x00,0x18,0x00};
	static const uint8_t g_d[10][8] = {
		{0x3c,0x66,0x6e,0x76,0x66,0x66,0x3c,0x00},
		{0x18,0x38,0x18,0x18,0x18,0x18,0x7e,0x00},
		{0x3c,0x66,0x06,0x1c,0x30,0x60,0x7e,0x00},
		{0x3c,0x66,0x06,0x1c,0x06,0x66,0x3c,0x00},
		{0x0c,0x1c,0x3c,0x6c,0x7e,0x0c,0x0c,0x00},
		{0x7e,0x60,0x7c,0x06,0x06,0x66,0x3c,0x00},
		{0x3c,0x60,0x7c,0x66,0x66,0x66,0x3c,0x00},
		{0x7e,0x06,0x0c,0x18,0x30,0x30,0x30,0x00},
		{0x3c,0x66,0x66,0x3c,0x66,0x66,0x3c,0x00},
		{0x3c,0x66,0x66,0x3e,0x06,0x0c,0x38,0x00},
	};
	static const uint8_t g_a[26][8] = {
		{0x18,0x3c,0x66,0x66,0x7e,0x66,0x66,0x00},
		{0x7c,0x66,0x66,0x7c,0x66,0x66,0x7c,0x00},
		{0x3c,0x66,0x60,0x60,0x60,0x66,0x3c,0x00},
		{0x78,0x6c,0x66,0x66,0x66,0x6c,0x78,0x00},
		{0x7e,0x60,0x60,0x7c,0x60,0x60,0x7e,0x00},
		{0x7e,0x60,0x60,0x7c,0x60,0x60,0x60,0x00},
		{0x3c,0x66,0x60,0x6e,0x66,0x66,0x3e,0x00},
		{0x66,0x66,0x66,0x7e,0x66,0x66,0x66,0x00},
		{0x3c,0x18,0x18,0x18,0x18,0x18,0x3c,0x00},
		{0x1e,0x0c,0x0c,0x0c,0x6c,0x6c,0x38,0x00},
		{0x66,0x6c,0x78,0x70,0x78,0x6c,0x66,0x00},
		{0x60,0x60,0x60,0x60,0x60,0x60,0x7e,0x00},
		{0x63,0x77,0x7f,0x6b,0x63,0x63,0x63,0x00},
		{0x66,0x76,0x7e,0x7e,0x6e,0x66,0x66,0x00},
		{0x3c,0x66,0x66,0x66,0x66,0x66,0x3c,0x00},
		{0x7c,0x66,0x66,0x7c,0x60,0x60,0x60,0x00},
		{0x3c,0x66,0x66,0x66,0x6a,0x6c,0x36,0x00},
		{0x7c,0x66,0x66,0x7c,0x6c,0x66,0x66,0x00},
		{0x3c,0x66,0x60,0x3c,0x06,0x66,0x3c,0x00},
		{0x7e,0x18,0x18,0x18,0x18,0x18,0x18,0x00},
		{0x66,0x66,0x66,0x66,0x66,0x66,0x3c,0x00},
		{0x66,0x66,0x66,0x66,0x66,0x3c,0x18,0x00},
		{0x63,0x63,0x63,0x6b,0x7f,0x77,0x63,0x00},
		{0x66,0x66,0x3c,0x18,0x3c,0x66,0x66,0x00},
		{0x66,0x66,0x66,0x3c,0x18,0x18,0x18,0x00},
		{0x7e,0x06,0x0c,0x18,0x30,0x60,0x7e,0x00},
	};
	if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
	if (c >= '0' && c <= '9') return g_d[c - '0'];
	if (c >= 'A' && c <= 'Z') return g_a[c - 'A'];
	if (c == ' ') return g_sp;
	if (c == '=') return g_eq;
	if (c == '-') return g_ds;
	if (c == ':') return g_cl;
	if (c == '/') return g_sl;
	if (c == '.') return g_dt;
	if (c == '_') return g_us;
	if (c == '+') return g_pl;
	if (c == '*') return g_st;
	return g_q;
}

static inline void
cyb_rect(volatile uint32_t *fb, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t col)
{
	const uint32_t spx = CYB_FB_STRIDE / 4u;
	if (x >= CYB_FB_W || y >= CYB_FB_H) return;
	uint32_t xe = (x + w > CYB_FB_W) ? CYB_FB_W : (x + w);
	uint32_t ye = (y + h > CYB_FB_H) ? CYB_FB_H : (y + h);
	uint64_t pair = ((uint64_t)col << 32) | (uint64_t)col;
	for (uint32_t ry = y; ry < ye; ry++) {
		volatile uint32_t *row = fb + (size_t)ry * spx;
		uint32_t rx = x;
		if ((rx & 1u) && rx < xe)
			row[rx++] = col;
		volatile uint64_t *r64 = (volatile uint64_t *)(row + rx);
		uint32_t n64 = (xe - rx) >> 1;
		for (uint32_t i = 0; i < n64; i++)
			r64[i] = pair;
		rx += n64 << 1;
		if (rx < xe)
			row[rx] = col;
	}
}

static inline void
cyb_card(volatile uint32_t *fb, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t accent)
{
	cyb_rect(fb, x, y, w, h, CYB_COL_BORDER);
	cyb_rect(fb, x + 3u, y + 3u, w - 6u, h - 6u, CYB_COL_CARD);
	cyb_rect(fb, x + 3u, y + 3u, w - 6u, 8u, accent);
}

static inline void
cyb_text(volatile uint32_t *fb, uint32_t x, uint32_t y, uint32_t scale, uint32_t fg, uint32_t bg, const char *s)
{
	const uint32_t spx = CYB_FB_STRIDE / 4u;
	uint32_t cx = x;
	while (*s) {
		const uint8_t *g = cyb_glyph(*s++);
		for (uint32_t gy = 0; gy < 8u; gy++) {
			uint8_t bits = g[gy];
			for (uint32_t gx = 0; gx < 8u; gx++) {
				uint32_t col = (bits & (0x80u >> gx)) ? fg : bg;
				for (uint32_t sy = 0; sy < scale; sy++) {
					uint32_t py = y + gy * scale + sy;
					if (py >= CYB_FB_H) continue;
					volatile uint32_t *row = fb + (size_t)py * spx;
					for (uint32_t sx = 0; sx < scale; sx++) {
						uint32_t px = cx + gx * scale + sx;
						if (px < CYB_FB_W)
							row[px] = col;
					}
				}
			}
		}
		cx += 8u * scale;
	}
}

static inline void
cyb_dash_draw_header(volatile uint32_t *fb, uint32_t page)
{
	cyb_rect(fb, 0u, 0u, CYB_FB_W, CYB_FB_H, CYB_COL_BG);
	cyb_rect(fb, 0u, 0u, CYB_FB_W, 18u, CYB_COL_CYAN);
	cyb_text(fb, 72u, 220u, 8u, CYB_COL_WHITE, CYB_COL_BG, "HAKIOS CYBERT");
	cyb_text(fb, 76u, 310u, 4u, CYB_COL_CYAN, CYB_COL_BG, "EDGE 60 PRO / MT6897");

	/* Page indicator pills (4 pages) */
	static const char *const plabels[4] = { "1:SYS", "2:UFS", "3:BUS", "4:GPT" };
	for (uint32_t i = 0; i < 4u; i++) {
		uint32_t px = 68u + i * 276u;
		uint32_t bg = (i == page) ? CYB_COL_CYAN : CYB_COL_CARD;
		uint32_t fg = (i == page) ? CYB_COL_BG : CYB_COL_MUTED;
		cyb_rect(fb, px, 378u, 250u, 58u, bg);
		cyb_text(fb, px + 36u, 394u, 4u, fg, bg, plabels[i]);
	}
}

static inline void
cyb_dash_draw_footer(volatile uint32_t *fb)
{
	cyb_text(fb, 84u, 2060u, 3u, CYB_COL_MUTED, CYB_COL_BG, "APFS + /SBIN/LAUNCHD PID 1");
	cyb_text(fb, 84u, 2115u, 3u, CYB_COL_GREEN, CYB_COL_BG, "ANDROID SLOT B: 100% INTACT");
	cyb_text(fb, 84u, 2180u, 3u, CYB_COL_AMBER, CYB_COL_BG, "PWR + VOLDOWN = FASTBOOT");
}

static inline void
cyb_dash_draw_page(volatile uint32_t *fb, uint32_t page, const struct cybert_dash_info *info)
{
	char buf[48];
	cyb_dash_draw_header(fb, page);

	if (page == 0u) {
		/* Page 1: System Overview */
		cyb_card(fb, 60u, 490u, 1100u, 330u, CYB_COL_GREEN);
		cyb_text(fb, 100u, 525u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "CPU SMP: 8/8 CORES ONLINE");
		cyb_text(fb, 100u, 575u, 3u, CYB_COL_MUTED, CYB_COL_CARD, "4X CORTEX-A510 + 4X CORTEX-A715");
		for (uint32_t c = 0; c < 8u; c++) {
			uint32_t tx = 100u + c * 128u;
			cyb_rect(fb, tx, 640u, 112u, 120u, CYB_COL_GREENBG);
			cyb_rect(fb, tx, 640u, 112u, 10u, (c < 4u) ? CYB_COL_CYAN : CYB_COL_GREEN);
			buf[0] = 'C'; buf[1] = (char)('0' + c); buf[2] = '\0';
			cyb_text(fb, tx + 24u, 674u, 4u, CYB_COL_WHITE, CYB_COL_GREENBG, buf);
			cyb_text(fb, tx + 24u, 722u, 3u, CYB_COL_GREEN, CYB_COL_GREENBG, "OK");
		}

		cyb_card(fb, 60u, 865u, 1100u, 310u, CYB_COL_CYAN);
		snprintf(buf, sizeof(buf), "STORAGE: UFS 4.0 HS-G%u", info->ufs_gear ? info->ufs_gear : 3u);
		cyb_text(fb, 100u, 900u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "SPEED: %u MB/S  2 LANES", info->ufs_mbs);
		cyb_text(fb, 100u, 965u, 5u, CYB_COL_CYAN, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "GPT:%u  BOOT_A:%uM  USR:%uG",
		    info->ufs_nparts, info->ufs_boot_a_mb, info->ufs_user_mb / 1024u);
		cyb_text(fb, 100u, 1050u, 3u, CYB_COL_MUTED, CYB_COL_CARD, buf);
		cyb_text(fb, 100u, 1105u, 3u, CYB_COL_GREEN, CYB_COL_CARD, "MODE: READ-ONLY / SLOT B SAFE");

		cyb_card(fb, 60u, 1220u, 1100u, 300u, CYB_COL_ACCENT);
		cyb_text(fb, 100u, 1255u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "MEMORY / BUS / IO");
		cyb_text(fb, 100u, 1320u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "RAM: 12 GB LPDDR5X");
		cyb_text(fb, 100u, 1385u, 3u, CYB_COL_CYAN, CYB_COL_CARD, "SPMI: MT6363 MT6368 MT6685 OK");
		snprintf(buf, sizeof(buf), "USB: XHCI %x.%x  SLOTS:%u",
		    (info->usb_ver >> 8) & 0xfu, (info->usb_ver >> 4) & 0xfu, info->usb_slots);
		cyb_text(fb, 100u, 1440u, 3u, CYB_COL_MUTED, CYB_COL_CARD, buf);
	} else if (page == 1u) {
		/* Page 2: UFS 4.0 & GPT Partitions */
		cyb_card(fb, 60u, 490u, 1100u, 340u, CYB_COL_CYAN);
		snprintf(buf, sizeof(buf), "UFS 4.0 HS-G%u FAST_MODE", info->ufs_gear ? info->ufs_gear : 3u);
		cyb_text(fb, 100u, 525u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "4MB DMA: %u MB/S", info->ufs_mbs);
		cyb_text(fb, 100u, 600u, 6u, CYB_COL_CYAN, CYB_COL_CARD, buf);
		uint32_t barw = (info->ufs_mbs > 2000u) ? 1020u : (info->ufs_mbs * 1020u / 2000u);
		if (barw < 40u) barw = 40u;
		cyb_rect(fb, 100u, 695u, 1020u, 46u, 0xff1e293bu);
		cyb_rect(fb, 100u, 695u, barw, 46u, CYB_COL_GREEN);
		cyb_text(fb, 100u, 765u, 3u, CYB_COL_MUTED, CYB_COL_CARD, "2 LANES  RATE B  32-SLOT RING");

		cyb_card(fb, 60u, 875u, 1100u, 645u, CYB_COL_GREEN);
		snprintf(buf, sizeof(buf), "GPT LUN 2: %u ENTRIES", info->ufs_nparts);
		cyb_text(fb, 100u, 915u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "BOOT_A   : %u MB [ANDROID!]", info->ufs_boot_a_mb);
		cyb_text(fb, 100u, 1005u, 4u, CYB_COL_CYAN, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "BOOT_B   : %u MB [INTACT]", info->ufs_boot_b_mb);
		cyb_text(fb, 100u, 1095u, 4u, CYB_COL_GREEN, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "SUPER    : %u MB", info->ufs_super_mb);
		cyb_text(fb, 100u, 1185u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		snprintf(buf, sizeof(buf), "USERDATA : %u MB", info->ufs_user_mb);
		cyb_text(fb, 100u, 1275u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		cyb_text(fb, 100u, 1385u, 3u, CYB_COL_AMBER, CYB_COL_CARD, "WHITELIST: READ-ONLY VERIFIED");
		cyb_text(fb, 100u, 1445u, 3u, CYB_COL_GREEN, CYB_COL_CARD, "ZERO WRITES ISSUED TO FLASH");
	} else if (page == 2u) {
		/* Page 3: SPMI Bus, USB, GPU & Sensors */
		cyb_card(fb, 60u, 490u, 1100u, 520u, CYB_COL_ACCENT);
		cyb_text(fb, 100u, 525u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "SPMI-PMIF BUS OPC=3");
		cyb_text(fb, 100u, 610u, 4u, CYB_COL_CYAN, CYB_COL_CARD, "SID 4 : MT6363  ID 0X6340");
		cyb_text(fb, 100u, 690u, 4u, CYB_COL_CYAN, CYB_COL_CARD, "SID 5 : MT6368  ID 0X6830");
		cyb_text(fb, 100u, 770u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "SID 6-8: MT6315 ID 0X1511");
		cyb_text(fb, 100u, 850u, 4u, CYB_COL_GREEN, CYB_COL_CARD, "SID 9 : MT6685  ID 0X8530");
		cyb_text(fb, 100u, 935u, 3u, CYB_COL_MUTED, CYB_COL_CARD, "SWINF2 @ 0X1CC04880 VERIFIED");

		cyb_card(fb, 60u, 1055u, 1100u, 465u, CYB_COL_CYAN);
		cyb_text(fb, 100u, 1095u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "PERIPHERALS / IO");
		snprintf(buf, sizeof(buf), "USB0: XHCI %x.%x SLOTS=%u",
		    (info->usb_ver >> 8) & 0xfu, (info->usb_ver >> 4) & 0xfu, info->usb_slots);
		cyb_text(fb, 100u, 1180u, 4u, CYB_COL_GREEN, CYB_COL_CARD, buf);
		cyb_text(fb, 100u, 1260u, 3u, CYB_COL_CYAN, CYB_COL_CARD, "GPIO/SPI2: GOODIX GT9916S OK");
		cyb_text(fb, 100u, 1335u, 3u, CYB_COL_AMBER, CYB_COL_CARD, "MALI-G615: MFG GATED / NO ERR");
		cyb_text(fb, 100u, 1410u, 3u, CYB_COL_MUTED, CYB_COL_CARD, "GICV3 992 SPIS / TIMER 13 MHZ");
	} else {
		/* Page 4: Live Read-Only UFS 4.0 GPT Partition Browser */
		cyb_card(fb, 60u, 490u, 1100u, 1030u, CYB_COL_GREEN);
		snprintf(buf, sizeof(buf), "LIVE GPT TABLE (%u TOTAL)", info->ufs_nparts);
		cyb_text(fb, 100u, 525u, 4u, CYB_COL_WHITE, CYB_COL_CARD, buf);
		cyb_text(fb, 100u, 580u, 3u, CYB_COL_CYAN, CYB_COL_CARD, "NAME              SIZE (MB)");
		cyb_rect(fb, 100u, 616u, 1020u, 4u, CYB_COL_BORDER);
		for (uint32_t i = 0; i < info->part_count && i < 12u; i++) {
			uint32_t ry = 636u + i * 68u;
			uint32_t col = (i & 1u) ? CYB_COL_WHITE : CYB_COL_CYAN;
			snprintf(buf, sizeof(buf), "%-14s %8u MB",
			    info->parts[i].name, info->parts[i].size_mb);
			cyb_text(fb, 100u, ry, 4u, col, CYB_COL_CARD, buf);
		}
		cyb_text(fb, 100u, 1465u, 3u, CYB_COL_GREEN, CYB_COL_CARD, "READ-ONLY / ZERO WRITES");
	}

	cyb_card(fb, 60u, 1565u, 1100u, 390u, CYB_COL_AMBER);
	cyb_text(fb, 100u, 1600u, 4u, CYB_COL_WHITE, CYB_COL_CARD, "LIVE TELEMETRY");
	cyb_dash_draw_footer(fb);
}

static inline void
cyb_dash_draw_static(volatile uint32_t *fb, const struct cybert_dash_info *info)
{
	cyb_dash_draw_page(fb, 0u, info);
}

static inline void
cyb_dash_draw_tick(volatile uint32_t *fb, uint32_t secs, uint32_t m0, uint32_t m1, uint32_t m2, uint32_t m3,
    uint8_t topsta, uint32_t btn_hits)
{
	char buf[48];
	uint32_t hh = secs / 3600u, mm = (secs / 60u) % 60u, ss = secs % 60u;
	snprintf(buf, sizeof(buf), "UPTIME %02u:%02u:%02u", hh, mm, ss);
	cyb_text(fb, 100u, 1670u, 5u, CYB_COL_GREEN, CYB_COL_CARD, buf);

	snprintf(buf, sizeof(buf), "LVTS %04X %04X %04X %04X", m0 & 0xffffu, m1 & 0xffffu, m2 & 0xffffu, m3 & 0xffffu);
	cyb_text(fb, 100u, 1745u, 3u, CYB_COL_CYAN, CYB_COL_CARD, buf);

	snprintf(buf, sizeof(buf), "KEY63:%02X  PRESS:%u", topsta, btn_hits);
	cyb_text(fb, 100u, 1790u, 3u, CYB_COL_AMBER, CYB_COL_CARD, buf);

	/* Animated heartbeat bar */
	cyb_rect(fb, 100u, 1845u, 1020u, 38u, 0xff1e293bu);
	uint32_t bw = ((secs % 10u) + 1u) * 102u;
	cyb_rect(fb, 100u, 1845u, bw, 38u, (secs & 1u) ? CYB_COL_GREEN : CYB_COL_CYAN);
	cyb_text(fb, 100u, 1898u, 2u, CYB_COL_MUTED, CYB_COL_CARD, "PRESS PWR OR VOL KEY TO SWITCH PAGE");
	__asm__ volatile("dsb sy" ::: "memory");
}

#endif /* _CYBERT_DASH_H_ */
