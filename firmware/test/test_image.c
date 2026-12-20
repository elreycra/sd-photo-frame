#include <stdlib.h>

#include "check.h"
#include "pf_image.h"
#include "samples.h"

#define MB (1024u * 1024u)

static pf_skip why_of(const void *data, size_t n, size_t memory, pf_image_info *info)
{
    pf_source src = memory_source(data, n);
    pf_image_info local;
    pf_skip why = PF_SKIP_COUNT;
    CHECK_ERR(pf_image_probe(&src, memory, info ? info : &local, &why), PF_OK);
    return why;
}

static void expect(const void *data, size_t n, pf_skip want)
{
    CHECK_TEXT(pf_skip_name(why_of(data, n, 16 * MB, NULL)), pf_skip_name(want));
}

/* A JPEG with an EXIF block: turned, and taken at a known time. */
static size_t with_exif(uint8_t *out, bool little, uint16_t orientation, const char *date)
{
    uint8_t e[128] = "Exif\0";
    uint8_t *t = e + 6;
    size_t n = 8;
#define PUT16(v) do { unsigned v_ = (v); t[n++] = (uint8_t)(little ? v_ : v_ >> 8); \
                      t[n++] = (uint8_t)(little ? v_ >> 8 : v_); } while (0)
#define PUT32(v) do { unsigned w_ = (v); if (little) { PUT16(w_ & 0xFFFF); PUT16(w_ >> 16); } \
                      else { PUT16(w_ >> 16); PUT16(w_ & 0xFFFF); } } while (0)
    memcpy(t, little ? "II*\0\x08\0\0\0" : "MM\0*\0\0\0\x08", 8);
    PUT16(2);
    PUT16(0x0112); PUT16(3); PUT32(1); PUT16(orientation); PUT16(0);
    PUT16(0x8769); PUT16(4); PUT32(1); PUT32(38);
    PUT32(0);
    PUT16(1);
    PUT16(0x9003); PUT16(2); PUT32(20); PUT32(56);
    PUT32(0);
    memcpy(t + n, date, 20);
    n += 20;

    uint8_t plain[200];
    size_t size = fake_jpeg(plain, sizeof plain, 4032, 3024, 1);
    size_t segment = 2 + 6 + n;
    out[0] = 0xFF; out[1] = 0xD8; out[2] = 0xFF; out[3] = 0xE1;
    out[4] = (uint8_t)(segment >> 8); out[5] = (uint8_t)segment;
    memcpy(out + 6, e, 6 + n);
    memcpy(out + 4 + segment, plain + 2, size - 2);
    return 4 + segment + size - 2;
}

void test_image(void)
{
    uint8_t b[512];
    pf_image_info info;
    size_t n = fake_jpeg(b, 300, 4032, 3024, 7);
    CHECK(why_of(b, n, 16 * MB, &info) == PF_SKIP_NONE);
    CHECK(info.width == 4032 && info.height == 3024 && info.components == 3);
    CHECK(info.orientation == 1 && !info.multi_pass && !info.taken[0]);

    /* Wrong names are common, so the content decides. */
    expect("\x89PNG\r\n\x1a\n........", 16, PF_SKIP_PNG);
    expect("\0\0\0\x18" "ftypheic....", 16, PF_SKIP_HEIC);
    expect("\0\0\0\x18" "ftypmif1....", 16, PF_SKIP_HEIC);
    expect("\0\0\0\x18" "ftypavif....", 16, PF_SKIP_OTHER_TYPE);
    expect("GIF89a..........", 16, PF_SKIP_OTHER_TYPE);
    expect("RIFF....WEBPVP8 ", 16, PF_SKIP_OTHER_TYPE);
    expect("", 0, PF_SKIP_DAMAGED);
    expect("just some text, not a photo", 27, PF_SKIP_DAMAGED);
    uint8_t zeros[4096] = { 0 };
    expect(zeros, sizeof zeros, PF_SKIP_DAMAGED);
    for (size_t cut = 0; cut < 35; cut++) CHECK(why_of(b, cut, 16 * MB, NULL) == PF_SKIP_DAMAGED);

#define CHANGED(offset, value, want) do { \
        uint8_t c[300]; memcpy(c, b, sizeof c); c[offset] = (value); expect(c, sizeof c, want); } while (0)
    CHANGED(6, 12, PF_SKIP_UNSUPPORTED_JPEG);          /* 12 bits per colour */
    CHANGED(3, 0xC3, PF_SKIP_UNSUPPORTED_JPEG);        /* lossless */
    CHANGED(3, 0xC9, PF_SKIP_UNSUPPORTED_JPEG);        /* arithmetic coding */
    CHANGED(13, 0x00, PF_SKIP_DAMAGED);                /* sampling of 0 */
    CHANGED(5, 5, PF_SKIP_DAMAGED);                    /* header length does not fit */
    CHANGED(4, 0xFF, PF_SKIP_DAMAGED);                 /* a length past the end */
#undef CHANGED

    /* Progressive needs the whole picture in memory: 3 bytes per pixel at 4:2:0. */
    b[3] = 0xC2;
    CHECK(why_of(b, n, 16 * MB, &info) == PF_SKIP_TOO_LARGE);
    CHECK(info.progressive && pf_image_coefficient_bytes(&info) == 4032ull * 3024 * 3);
    CHECK(why_of(b, n, 64 * MB, NULL) == PF_SKIP_NONE);
    fake_jpeg(b, n, 2560, 1920, 7);
    b[3] = 0xC2;
    CHECK(why_of(b, n, 16 * MB, NULL) == PF_SKIP_NONE);
    /* Baseline, but the first pass has only one of three colours. */
    fake_jpeg(b, n, 4032, 3024, 7);
    uint8_t one_colour[] = { 0xFF, 0xDA, 0, 8, 1, 1, 0, 0, 63, 0 };
    memcpy(b + 21, one_colour, sizeof one_colour);
    CHECK(why_of(b, n, 16 * MB, &info) == PF_SKIP_TOO_LARGE && !info.progressive && info.multi_pass);
    fake_jpeg(b, n, 65500, 65500, 7);
    CHECK(why_of(b, n, 16 * MB, NULL) == PF_SKIP_TOO_LARGE);
    fake_jpeg(b, n, 16320, 12240, 7);  /* a 200 megapixel phone */
    CHECK(why_of(b, n, 16 * MB, NULL) == PF_SKIP_NONE);

    for (int little = 0; little < 2; little++) {
        n = with_exif(b, little, 6, "2026:12:20 15:30:12");
        CHECK(why_of(b, n, 16 * MB, &info) == PF_SKIP_NONE);
        CHECK(info.orientation == 6 && info.width == 4032);
        CHECK_TEXT(info.taken, "2026-12-20T15:30:12");
        n = with_exif(b, little, 9, "0000:00:00 00:00:00");
        CHECK(why_of(b, n, 16 * MB, &info) == PF_SKIP_NONE);
        CHECK(info.orientation == 1 && !info.taken[0]);
    }

    CHECK(pf_image_skip_by_name("a.jpg") == PF_SKIP_NONE);
    CHECK(pf_image_skip_by_name("A.B.JPEG") == PF_SKIP_NONE);
    CHECK(pf_image_skip_by_name("IMG_1.HEIC") == PF_SKIP_HEIC);
    CHECK(pf_image_skip_by_name("x.png") == PF_SKIP_PNG);
    CHECK(pf_image_skip_by_name("clip.mov") == PF_SKIP_OTHER_TYPE);
    CHECK(pf_image_skip_by_name("README") == PF_SKIP_OTHER_TYPE);
    for (int i = 0; i < PF_SKIP_COUNT; i++)
        CHECK(pf_skip_from_name(pf_skip_name((pf_skip)i)) == (pf_skip)i);
}
