/* Included by the temporary diagnostic qemu-init, never the phone loader. */
#include "fb_console.inc"

struct panel_event {
    uint64_t timestamp;
    uint32_t type, finger, x, y;
};

struct panel {
    struct fb_console fb;
    uint64_t cores, memory;
    unsigned touch, x, y, pressed;
    uint64_t visited;
    unsigned count;
    unsigned page, high_contrast, hide_coordinates;
};

enum { PANEL_SYSTEM, PANEL_GPU, PANEL_SETTINGS };

#define INK 0xff0b1220u
#define CARD 0xff192638u
#define WHITE 0xffedf6ffu
#define MUTED 0xff9baec5u
#define MINT 0xff56edc2u
#define BLUE 0xff84b8ffu

static void box(struct panel *p, unsigned x, unsigned y, unsigned w, unsigned h, uint32_t c)
{
    fb_console_fill_rect(&p->fb, x, y, w, h, c);
}

static void label(struct panel *p, unsigned x, unsigned y, unsigned s, uint32_t c, const char *t)
{
    for (; *t; ++t, x += 8*s) {
        const uint8_t *g = glyph_for(*t);
        for (unsigned r = 0; r < 8; ++r)
            for (unsigned k = 0; k < 8; ++k)
                if (g[r] & (128u >> k))
                    box(p, x+k*s, y+r*s, s, s, c);
    }
}

static void value(struct panel *p, unsigned x, unsigned y, unsigned scale, uint64_t n)
{
    char text[24];
    unsigned i = sizeof(text) - 1;
    text[i] = 0;
    do {
        text[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    label(p, x, y, scale, WHITE, text+i);
}

static void panel_render(struct panel *p)
{
    uint32_t accent = p->high_contrast ? WHITE : MINT;
    box(p, 0, 0, 1125, 2436, INK);
    for (unsigned i = 0; i < 3; ++i)
        box(p, 72+i*27, 125-i*15, 18, 24+i*15, MINT);
    label(p, 180, 103, 6, WHITE, "HAKIOS");
    label(p, 780, 110, 4, MINT, "QEMU VIRT");
    box(p, 72, 209, 980, 3, CARD);
    label(p, 72, 300, 5, MUTED, "CYBERT / DIAGNOSTICO");
    label(p, 72, 404, 12, WHITE, p->touch ? "TOQUE" :
          p->page == PANEL_GPU ? "GRAFICOS" :
          p->page == PANEL_SETTINGS ? "AJUSTES" : "SISTEMA");
    if (p->page == PANEL_GPU) {
        box(p, 72, 623, 980, 362, CARD);
        label(p, 120, 680, 5, MUTED, "GPU ALVO");
        label(p, 120, 800, 8, WHITE, "MALI G615 MC6");
        box(p, 72, 1032, 980, 362, CARD);
        label(p, 120, 1090, 5, MUTED, "RENDERIZACAO ATUAL");
        label(p, 120, 1210, 7, accent, "CPU / RAMFB");
        box(p, 72, 1441, 980, 362, CARD);
        label(p, 120, 1499, 5, MUTED, "GPU FISICA");
        label(p, 120, 1610, 5, WHITE, "NAO EXPOSTA NO QEMU");
        label(p, 72, 1930, 4, MUTED, "ACELERACAO A VALIDAR");
    } else if (p->page == PANEL_SETTINGS) {
        box(p, 72, 623, 980, 310, CARD);
        label(p, 120, 681, 5, WHITE, "DESTAQUE BRANCO");
        label(p, 120, 806, 5, accent, p->high_contrast ? "ATIVO" : "DESATIVADO");
        box(p, 72, 980, 980, 310, CARD);
        label(p, 120, 1038, 5, WHITE, "COORDENADAS DE TOQUE");
        label(p, 120, 1163, 5, accent, p->hide_coordinates ? "OCULTAS" : "VISIVEIS");
        label(p, 72, 1440, 4, MUTED, "AJUSTES DESTA SESSAO");
        label(p, 72, 1520, 4, MUTED, "TOQUE EM UM CARTAO");
    } else if (!p->touch) {
        box(p, 72, 623, 980, 482, CARD);
        label(p, 120, 683, 5, MINT, "CPUS ATIVAS");
        value(p, 120, 790, 18, p->cores);
        for (unsigned i = 0; i < 8; ++i)
            box(p, 120+i*112, 1008, 94, 35, i < p->cores ? MINT : INK);
        box(p, 72, 1142, 980, 390, CARD);
        label(p, 120, 1205, 5, BLUE, "MEMORIA DO XNU");
        value(p, 120, 1320, 16, p->memory >> 20);
        label(p, 702, 1390, 6, MUTED, "MIB");
        label(p, 72, 1660, 5, MUTED, "SUPERFICIE");
        label(p, 665, 1660, 4, WHITE, "1125 X 2436");
        box(p, 72, 1776, 980, 3, CARD);
        label(p, 72, 1850, 5, MUTED, "RAIZ");
        label(p, 722, 1850, 4, WHITE, "APFS MD0");
        box(p, 72, 1940, 470, 83, CARD);
        box(p, 582, 1940, 470, 83, CARD);
        label(p, 124, 1965, 4, accent, "GRAFICOS");
        label(p, 634, 1965, 4, accent, "AJUSTES");
        label(p, 72, 2080, 4, MINT, "TOQUE EM TESTAR PARA INICIAR");
    } else {
        label(p, 72, 545, 4, MUTED, "AREAS");
        value(p, 268, 545, 4, p->count);
        label(p, 350, 545, 4, MUTED, "/ 64");
        box(p, 740, 464, 312, 124, CARD);
        label(p, 800, 510, 4, MINT, "LIMPAR");
        box(p, 72, 623, 980, 1160, CARD);
        for (unsigned i = 0; i < 64; ++i) {
            if (p->visited & (UINT64_C(1) << i))
                box(p, 114+112*(i%8), 677+132*(i/8), 110, 130, 0xff16685eu);
        }
        for (unsigned i = 0; i <= 8; ++i) {
            box(p, 112+112*i, 675, 2, 1056, 0xff304458);
            box(p, 112, 675+132*i, 896, 2, 0xff304458);
        }
        unsigned x = p->x, y = p->y;
        uint32_t color = p->pressed ? MINT : BLUE;
        box(p, x-2, 670, 5, 1060, color);
        box(p, 112, y-2, 896, 5, color);
        box(p, x-26, y-26, 53, 53, color);
        box(p, x-13, y-13, 27, 27, INK);
        if (!p->hide_coordinates) {
            label(p, 72, 1870, 6, MUTED, "X");
            value(p, 155, 1870, 6, x);
            label(p, 575, 1870, 6, MUTED, "Y");
            value(p, 660, 1870, 6, y);
        }
        label(p, 72, 2040, 4, color, p->count == 64 ? "GRADE COMPLETA" :
              (p->pressed ? "CONTATO ATIVO" : "ARRASTE NA GRADE"));
    }
    box(p, 72, 2180, 980, 165, accent);
    label(p, 418, 2240, 6, INK, (p->touch || p->page != PANEL_SYSTEM) ? "VOLTAR" : "TESTAR");
}

static int panel_handle(struct panel *p, struct panel_event e)
{
    if (e.type == 4 && e.finger == 4) {
        p->touch = p->pressed = 0;
        p->page = PANEL_SYSTEM;
        return 1;
    }
    if (e.finger || e.type < 1 || e.type > 3 || e.x > 65535 || e.y > 65535)
        return 0;
    unsigned x = e.x*1125u >> 16, y = e.y*2436u >> 16;
    if (e.type == 1 && x >= 72 && x < 1052 && y >= 2180 && y < 2345) {
        if (p->page != PANEL_SYSTEM) {
            p->page = PANEL_SYSTEM;
            return 1;
        }
        p->touch ^= 1;
        p->visited = p->count = 0;
        p->pressed = 0;
        p->x = 560;
        p->y = 1203;
        return 1;
    }
    if (!p->touch && e.type == 1) {
        if (p->page == PANEL_SYSTEM && y >= 1940 && y < 2023) {
            if (x >= 72 && x < 542) p->page = PANEL_GPU;
            else if (x >= 582 && x < 1052) p->page = PANEL_SETTINGS;
            else return 0;
            return 1;
        }
        if (p->page == PANEL_SETTINGS && x >= 72 && x < 1052) {
            if (y >= 623 && y < 933) p->high_contrast ^= 1;
            else if (y >= 980 && y < 1290) p->hide_coordinates ^= 1;
            else return 0;
            return 1;
        }
    }
    if (p->touch && e.type == 1 && x >= 740 && x < 1052 && y >= 464 && y < 588) {
        p->visited = p->count = p->pressed = 0;
        p->x = 560;
        p->y = 1203;
        return 1;
    }
    if (!p->touch || (e.type != 1 && !p->pressed))
        return 0;
    if (e.type == 1 && (x < 112 || x > 1008 || y < 675 || y > 1731))
        return 0;
    p->x = x < 112 ? 112 : x > 1008 ? 1008 : x;
    p->y = y < 675 ? 675 : y > 1731 ? 1731 : y;
    /* Display a clamped cursor, but don't credit samples outside the grid. */
    if (x >= 112 && x <= 1008 && y >= 675 && y <= 1731) {
        unsigned col = x == 1008 ? 7 : (x-112)/112;
        unsigned row = y == 1731 ? 7 : (y-675)/132;
        uint64_t bit = UINT64_C(1) << (8*row + col);
        if (!(p->visited & bit)) {
            p->visited |= bit;
            ++p->count;
        }
    }
    p->pressed = e.type != 3;
    return 1;
}
