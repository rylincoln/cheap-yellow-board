#include <stdint.h>

#include "check.h"
#include "jpeg_scale.h"

/* The decoder shrinks by 1, 2, 4 or 8. The largest shrink that covers the
   place the photo goes, or falls short by no more than a sixteenth, which
   the resample makes up: a 4K camera frame at 1/8 is 480x270 for a 480x272
   screen, and 1/8 skips the decoder's inverse transform, so it is several
   times faster than 1/4. */
static void test_scale_covers_target(void)
{
    CHECK(jpeg_scale_shift(3840, 2160, 480, 272) == 3); /* 480x270 */
    CHECK(jpeg_scale_shift(1920, 1080, 480, 272) == 2); /* 480x270 */
    CHECK(jpeg_scale_shift(1280, 720, 480, 272) == 1);  /* 640x360; 320x180 is far short */
    CHECK(jpeg_scale_shift(2560, 1440, 480, 272) == 2); /* 640x360 */
    CHECK(jpeg_scale_shift(320, 180, 132, 82) == 1);    /* 160x90 */
    CHECK(jpeg_scale_shift(4000, 3000, 132, 82) == 3);  /* 500x375 */
    CHECK(jpeg_scale_shift(1088, 544, 272, 136) == 2);  /* exactly covers */
    CHECK(jpeg_scale_shift(2000, 1000, 272, 136) == 2); /* 1/8 is 250x125: too short */
}

static void test_scale_small_photo(void)
{
    CHECK(jpeg_scale_shift(320, 180, 480, 272) == 0);
    CHECK(jpeg_scale_shift(0, 0, 480, 272) == 0);
}

/* tjpgd drops a partial pixel at the right and bottom edges when it
   shrinks: its last block's size is shifted down. */
static void test_scaled_size_rounds_down(void)
{
    CHECK(jpeg_scaled(1081, 1) == 540);
    CHECK(jpeg_scaled(1080, 3) == 135);
    CHECK(jpeg_scaled(15, 3) == 1);
    CHECK(jpeg_scaled(7, 3) == 0);
}

/* The photo is resized to just cover its place: one side fits exactly, the
   other spills over and the UI crops it, so LVGL draws it unscaled. */
static void test_cover_size(void)
{
    int w, h;
    jpeg_cover_size(960, 540, 480, 272, &w, &h); /* wider than the screen */
    CHECK(w == 484 && h == 272);
    jpeg_cover_size(500, 375, 132, 82, &w, &h); /* taller than the tile */
    CHECK(w == 132 && h == 99);
    jpeg_cover_size(200, 200, 156, 156, &w, &h);
    CHECK(w == 156 && h == 156);
    jpeg_cover_size(160, 90, 132, 82, &w, &h); /* 145.8 wide rounds to 146 */
    CHECK(w == 146 && h == 82);
    jpeg_cover_size(100, 60, 132, 82, &w, &h); /* a small photo grows */
    CHECK(w == 137 && h == 82);
}

static uint16_t rgb(int r, int g, int b)
{
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void test_resample_same_size_copies(void)
{
    const uint16_t source[6] = {rgb(1, 2, 3), rgb(31, 0, 0), rgb(0, 63, 0),
                                rgb(0, 0, 31), rgb(5, 6, 7), rgb(31, 63, 31)};
    uint16_t out[6] = {0};
    rgb565_resample(source, 3, 2, out, 3, 2);
    CHECK(memcmp(source, out, sizeof(out)) == 0);
}

/* Halving lands each output pixel between four inputs: their average. */
static void test_resample_half_averages(void)
{
    const uint16_t source[8] = {rgb(31, 0, 0), rgb(0, 0, 0), rgb(4, 8, 2), rgb(4, 8, 2),
                                rgb(31, 0, 0), rgb(0, 0, 0), rgb(4, 8, 2), rgb(4, 8, 2)};
    uint16_t out[2] = {0};
    rgb565_resample(source, 4, 2, out, 2, 1);
    CHECK(out[0] == rgb(16, 0, 0)); /* 15.5 rounds up */
    CHECK(out[1] == rgb(4, 8, 2));
}

static void test_resample_solid_stays_solid(void)
{
    uint16_t source[16 * 9];
    for (int i = 0; i < 16 * 9; i++) {
        source[i] = rgb(20, 40, 10);
    }
    uint16_t out[7 * 5];
    rgb565_resample(source, 16, 9, out, 7, 5);
    int same = 0;
    for (int i = 0; i < 7 * 5; i++) {
        same += out[i] == rgb(20, 40, 10);
    }
    CHECK(same == 7 * 5);
    uint16_t grown[33 * 20];
    rgb565_resample(source, 16, 9, grown, 33, 20);
    same = 0;
    for (int i = 0; i < 33 * 20; i++) {
        same += grown[i] == rgb(20, 40, 10);
    }
    CHECK(same == 33 * 20);
}

int main(void)
{
    test_cover_size();
    test_resample_same_size_copies();
    test_resample_half_averages();
    test_resample_solid_stays_solid();
    test_scale_covers_target();
    test_scale_small_photo();
    test_scaled_size_rounds_down();
    CHECK_DONE();
}
