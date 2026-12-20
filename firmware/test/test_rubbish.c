/* Feeds broken input to everything that reads files or the network. The
 * address and undefined behaviour checkers in this build stop the test at the
 * first bad memory access. Always the same input, so a failure repeats. */
#include <stdlib.h>

#include "check.h"
#include "pf_decode.h"
#include "pf_envelope.h"
#include "pf_image.h"
#include "pf_json.h"
#include "samples.h"

/* An exact copy with a few changes, so any read past the end is caught. */
static uint8_t *damage(const uint8_t *in, size_t n, uint32_t *r, size_t *len)
{
    *len = next_random(r) % 4 ? n : next_random(r) % (n + 1);
    uint8_t *b = malloc(*len ? *len : 1);
    memcpy(b, in, *len);
    /* Most changes go to the front, where the lengths and tables are. */
    size_t zone = next_random(r) % 3 ? (*len < 700 ? *len : 700) : *len;
    for (uint32_t k = 0, changes = 1 + next_random(r) % 6; zone && k < changes; k++) {
        static const uint8_t nasty[] = { 0, 1, 0x7F, 0x80, 0xFE, 0xFF };
        size_t at = next_random(r) % zone;
        b[at] = next_random(r) % 2 ? (uint8_t)next_random(r) : nasty[next_random(r) % 6];
    }
    return b;
}

static void damaged_photos(const sample *s, uint32_t seed)
{
    static uint16_t out[320 * 200];
    uint32_t r = seed;
    int decoded = 0, refused = 0;
    size_t n;
    uint8_t *jpeg = make_jpeg(s, &n);
    for (int i = 0; i < 6000; i++) {
        size_t len;
        uint8_t *b = damage(jpeg, n, &r, &len);
        pf_source src = memory_source(b, len);
        /* A screen larger and one smaller than the photo, at every turn. */
        uint16_t w = i % 8 < 4 ? 320 : 96, h = i % 8 < 4 ? 200 : 60;
        pf_decode_options o = { .view = { w, h, (uint16_t)(i % 4 * 90) }, .memory_limit = 4u << 20 };
        pf_decode_result res;
        if (pf_decode_jpeg(&src, &o, out, &res) == PF_OK) decoded++; else refused++;
        CHECK(res.box.left + res.box.width <= w && res.box.top + res.box.height <= h);
        free(b);
    }
    free(jpeg);
    CHECK(decoded > 300 && refused > 300);
}

/* One per kind of photo, so they can run at the same time. */
void test_damaged_photo(void)
{
    damaged_photos(&(sample){ .width = 200, .height = 150, .quality = 70, .orientation = 6 }, 2026);
}

void test_damaged_progressive(void)
{
    damaged_photos(&(sample){ .width = 200, .height = 150, .quality = 70, .progressive = true, .orientation = 3 }, 2027);
}

void test_damaged_passes(void)
{
    damaged_photos(&(sample){ .width = 97, .height = 61, .quality = 70, .h_samp = 1, .v_samp = 1,
                              .one_pass_per_colour = true }, 2028);
}

void test_rubbish(void)
{
    static uint16_t out[320 * 200];
    uint32_t r = 2029;

    /* A tiny file that asks for endless passes over the picture. */
    sample s = { .width = 1000, .height = 1000, .quality = 10, .progressive = true, .quadrants = true };
    size_t n;
    uint8_t *jpeg = make_jpeg(&s, &n);
    size_t last = n - 2;  /* where the end marker is */
    size_t scan = last;
    while (scan > 2 && !(jpeg[scan] == 0xFF && jpeg[scan + 1] == 0xDA)) scan--;
    size_t pass = last - scan;
    uint8_t *bomb = malloc(n + pass * 500);
    memcpy(bomb, jpeg, n);
    for (size_t i = 0; i < 500; i++) memcpy(bomb + last + i * pass, jpeg + scan, pass);
    pf_source src = memory_source(bomb, last + 500 * pass);
    pf_decode_options o = { .view = { 320, 200, 0 }, .memory_limit = 16u << 20 };
    pf_decode_result res;
    CHECK_ERR(pf_decode_jpeg(&src, &o, out, &res), PF_ERR_NOT_SHOWABLE);
    free(bomb);
    free(jpeg);

    const char *json = "{\"takenAt\":\"2026-12-20T15:30:12.5Z\",\"caption\":\"\\ud83c\\udf86 \xc3\xa9\",\"x\":[1,{\"y\":-2.5e1}]}";
    for (int i = 0; i < 60000; i++) {
        size_t len;
        uint8_t *b = damage((const uint8_t *)json, strlen(json), &r, &len);
        pf_photo_meta m;
        pf_meta_parse(b, len, &m);
        /* Whatever comes out is clean text of a sane length. */
        CHECK(strlen(m.caption) <= PF_CAPTION_MAX && (!m.taken[0] || pf_taken_valid(m.taken)));
        for (const uint8_t *p = (const uint8_t *)m.caption; *p;) {
            size_t c = pf_utf8_length(p, strlen((const char *)p));
            if (!c) { FAIL("valid UTF-8"); break; }
            p += c;
        }
        free(b);
    }
}
