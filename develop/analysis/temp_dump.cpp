#define _CRT_SECURE_NO_WARNINGS
#include "runtime.h"

/* host-side: palette helper. prepare.py reinstalls this file.
   A mechanical lift of PageFlip cannot emit this definition, and
   FadePal still calls note_visible_palette. */

/* Brightest CurrPal of the latest content fade-in. note_visible_palette updates
   while the palette sum is non-decreasing (fade-in or steady) and freezes while
   it falls, so a fade-out leaves the peak palette behind. Fades whose source is
   all-black (between cards) or all-0x3F (the white flash between presentation
   cards) are transitions, not content palettes, and are skipped: the logo card
   ends on one, and its real palette is the gray ramp of the last content
   fade-in. See runtime.h. */
static uint8_t s_pal_track[768];
static unsigned s_pal_track_sum = 0;
static unsigned s_pal_track_prev = 0;
static bool s_pal_track_set = false;

void note_visible_palette(unsigned src_sum, unsigned src_bytes)
{
    unsigned sum = 0;
    bool saturated = true;
    for (int i = 0; i < 768; ++i) {
        uint8_t b = g.CurrPal[i];
        sum += b;
        if (b != 0x3F) saturated = false;
    }
    /* src_sum == ~0u: no fade context (live dump); judge by the palette alone. */
    bool src_is_content = src_sum == 0xFFFFFFFFu ||
                          (src_sum > 0 && src_sum < src_bytes * 0x3Fu);
    if (sum && !saturated && src_is_content && sum >= s_pal_track_prev) {
        for (int i = 0; i < 768; ++i) s_pal_track[i] = g.CurrPal[i];
        s_pal_track_sum = sum;
        s_pal_track_set = true;
    }
    s_pal_track_prev = sum;
}

bool temp_want(const char *path)
{
    (void)path;
    return false;
}

void temp_dump_fb_geom(const char *path, int w, int h, int pitch)
{
    (void)path;
    (void)w;
    (void)h;
    (void)pitch;
}

void temp_copydiff_report(void)
{
}

void temp_dump_fb_at(const char *path, uint32_t fb_off, int w, int h, int pitch)
{
    (void)path;
    (void)fb_off;
    (void)w;
    (void)h;
    (void)pitch;
}

void temp_dump_mem_bmp(const char *path, const uint8_t *fb, int w, int h, int pitch)
{
    (void)path;
    (void)fb;
    (void)w;
    (void)h;
    (void)pitch;
}

void temp_dump_far(const char *path, uint32_t off, uint32_t size)
{
    (void)path;
    (void)off;
    (void)size;
}
