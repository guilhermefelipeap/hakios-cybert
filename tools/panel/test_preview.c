#include <assert.h>
#include "preview.c"

static struct panel_event sample(unsigned type, unsigned x, unsigned y)
{
    return (struct panel_event){0, type, 0, (x*65536+1124)/1125, (y*65536+2435)/2436};
}

static void check_coverage(void)
{
    struct panel p = { .touch = 1 };
    assert(!panel_handle(&p, sample(2, 560, 1203)));
    assert(!panel_handle(&p, sample(1, 111, 675)));
    assert(panel_handle(&p, sample(1, 112, 675)));
    assert(panel_handle(&p, sample(2, 112, 675)));
    assert(panel_handle(&p, sample(3, 1050, 1740)));
    assert(p.count == 1 && p.visited == 1);
    assert(panel_handle(&p, sample(1, 1008, 1731)));
    assert(p.count == 2 && p.visited == (UINT64_C(1) | (UINT64_C(1) << 63)));
    assert(panel_handle(&p, sample(3, 1008, 1731)));
    assert(panel_handle(&p, sample(1, 900, 505)));
    assert(!p.count && !p.visited && !p.pressed);
    for (unsigned i = 0; i < 64; ++i) {
        unsigned x = 168 + 112*(i%8), y = 741 + 132*(i/8);
        assert(panel_handle(&p, sample(1, x, y)));
        assert(panel_handle(&p, sample(3, x, y)));
        assert(p.count == i + 1);
    }
    assert(p.visited == UINT64_MAX);
    assert(panel_handle(&p, sample(1, 900, 505)));
    assert(!p.count && !p.visited);
}

int main(void)
{
    check_coverage();
    struct panel navigation = {0};
    assert(panel_handle(&navigation, sample(1, 300, 1980)));
    assert(navigation.page == PANEL_GPU && !navigation.touch);
    assert(!panel_handle(&navigation, sample(1, 300, 800)));
    assert(panel_handle(&navigation, sample(1, 560, 2250)));
    assert(navigation.page == PANEL_SYSTEM);
    assert(panel_handle(&navigation, sample(1, 800, 1980)));
    assert(navigation.page == PANEL_SETTINGS);
    assert(panel_handle(&navigation, sample(1, 300, 800)));
    assert(navigation.high_contrast);
    assert(panel_handle(&navigation, sample(1, 300, 1100)));
    assert(navigation.hide_coordinates);
    assert(panel_handle(&navigation, (struct panel_event){0, 4, 4, 0, 0}));
    assert(navigation.page == PANEL_SYSTEM && navigation.high_contrast &&
           navigation.hide_coordinates);
    assert(panel_handle(&navigation, sample(1, 560, 2250)));
    assert(navigation.touch);
    assert(frame(0, 0, 0));
    assert(pixels[2250][750] == 0xffc2ed56);
    assert(!frame(1, 0, 0));
    assert(frame(1, 32768, 60800));
    assert(!frame(3, 32768, 60800));
    assert(frame(1, 16384, 40960));
    assert(pixels[1522][300] == 0xffc2ed56);
    assert(frame(2, 49152, 24576));
    assert(pixels[913][862] == 0xffc2ed56);
    assert(frame(3, 49152, 24576));
    assert(pixels[913][862] == 0xffffb884);
    assert(preview.count == 2);
    assert(frame(1, 52000, 14000));
    assert(!preview.count && !preview.visited);
    assert(frame(4, 0, 0));
    assert(!preview.touch && !preview.pressed);
    return 0;
}
