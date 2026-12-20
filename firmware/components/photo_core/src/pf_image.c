#include "pf_image.h"

#include <string.h>
#include <strings.h>

static const char *const SKIP_NAMES[PF_SKIP_COUNT] = {
    [PF_SKIP_NONE] = "none",
    [PF_SKIP_HEIC] = "heic",
    [PF_SKIP_PNG] = "png",
    [PF_SKIP_OTHER_TYPE] = "other_type",
    [PF_SKIP_DAMAGED] = "damaged",
    [PF_SKIP_UNSUPPORTED_JPEG] = "unsupported_jpeg",
    [PF_SKIP_TOO_LARGE] = "too_large",
    [PF_SKIP_NAME_TOO_LONG] = "name_too_long",
    [PF_SKIP_UNREADABLE] = "unreadable",
};

const char *pf_skip_name(pf_skip why)
{
    return (unsigned)why < PF_SKIP_COUNT ? SKIP_NAMES[why] : "unknown";
}

pf_skip pf_skip_from_name(const char *name)
{
    for (int i = 0; i < PF_SKIP_COUNT; i++)
        if (!strcmp(name, SKIP_NAMES[i])) return (pf_skip)i;
    return PF_SKIP_COUNT;
}

pf_skip pf_image_skip_by_name(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot) return PF_SKIP_OTHER_TYPE;
    static const char *const jpeg[] = { ".jpg", ".jpeg", ".jpe", ".jfif" };
    for (size_t i = 0; i < sizeof jpeg / sizeof *jpeg; i++)
        if (!strcasecmp(dot, jpeg[i])) return PF_SKIP_NONE;
    if (!strcasecmp(dot, ".heic") || !strcasecmp(dot, ".heif")) return PF_SKIP_HEIC;
    if (!strcasecmp(dot, ".png")) return PF_SKIP_PNG;
    return PF_SKIP_OTHER_TYPE;
}

/* ---- buffered reading ---- */

typedef struct {
    const pf_source *src;
    uint32_t start;
    uint32_t len;
    pf_err err;
    uint8_t buf[1024];
} window;

/* false if the bytes are outside the file or the card failed (w->err). */
static bool fetch(window *w, uint32_t offset, void *out, uint32_t n)
{
    if (w->err || offset > w->src->size || n > w->src->size - offset) return false;
    if (offset < w->start || offset + n > w->start + w->len) {
        uint32_t len = w->src->size - offset;
        if (len > sizeof w->buf) len = sizeof w->buf;
        if (n > len) return false;
        w->len = 0;
        w->err = w->src->read_at(w->src->ctx, offset, w->buf, len);
        if (w->err) return false;
        w->start = offset;
        w->len = len;
    }
    memcpy(out, w->buf + (offset - w->start), n);
    return true;
}

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }

/* ---- EXIF ---- */

typedef struct {
    window *w;
    uint32_t base;  /* where the TIFF header starts in the file */
    uint32_t size;  /* bytes from base to the end of the segment */
    bool little;
} tiff;

static bool tiff_read(tiff *t, uint32_t offset, void *out, uint32_t n)
{
    if (offset > t->size || n > t->size - offset) return false;
    return fetch(t->w, t->base + offset, out, n);
}

static uint32_t tiff_16(const tiff *t, const uint8_t *p)
{
    return t->little ? (uint32_t)p[1] << 8 | p[0] : be16(p);
}

static uint32_t tiff_32(const tiff *t, const uint8_t *p)
{
    return t->little ? tiff_16(t, p + 2) << 16 | tiff_16(t, p)
                     : tiff_16(t, p) << 16 | tiff_16(t, p + 2);
}

/* "2026:12:20 15:30:12" becomes "2026-12-20T15:30:12". */
static void read_exif_date(tiff *t, uint32_t offset, char out[20])
{
    static const char shape[] = "dddd:dd:dd dd:dd:dd";
    char s[19];
    if (!tiff_read(t, offset, s, sizeof s)) return;
    for (size_t i = 0; i < sizeof s; i++) {
        bool digit = s[i] >= '0' && s[i] <= '9';
        if (shape[i] == 'd' ? !digit : s[i] != shape[i]) return;
    }
#define TWO(i) ((s[i] - '0') * 10 + (s[(i) + 1] - '0'))
    if (TWO(0) < 18 || TWO(5) < 1 || TWO(5) > 12 || TWO(8) < 1 || TWO(8) > 31 ||
        TWO(11) > 23 || TWO(14) > 59 || TWO(17) > 60) return;
#undef TWO
    s[4] = s[7] = '-';
    s[10] = 'T';
    memcpy(out, s, sizeof s);
    out[19] = '\0';
}

static void read_exif_folder(tiff *t, uint32_t offset, pf_image_info *info, uint32_t *sub)
{
    uint8_t e[12];
    if (!tiff_read(t, offset, e, 2)) return;
    uint32_t count = tiff_16(t, e);
    if (count > 512) return;
    for (uint32_t i = 0; i < count; i++) {
        if (!tiff_read(t, offset + 2 + i * 12, e, 12)) return;
        uint32_t tag = tiff_16(t, e), type = tiff_16(t, e + 2), n = tiff_32(t, e + 4);
        if (tag == 0x0112 && type == 3 && n == 1) {
            uint32_t v = tiff_16(t, e + 8);
            if (v >= 1 && v <= 8) info->orientation = (uint8_t)v;
        } else if (tag == 0x8769 && type == 4 && n == 1) {
            if (sub) *sub = tiff_32(t, e + 8);
        } else if (tag == 0x9003 && type == 2 && n >= 19) {
            read_exif_date(t, tiff_32(t, e + 8), info->taken);
        }
    }
}

static void read_exif(window *w, uint32_t start, uint32_t size, pf_image_info *info)
{
    uint8_t h[14];
    if (size < sizeof h || !fetch(w, start, h, sizeof h)) return;
    if (memcmp(h, "Exif\0\0", 6)) return;
    tiff t = { .w = w, .base = start + 6, .size = size - 6 };
    if (!memcmp(h + 6, "II", 2)) t.little = true;
    else if (memcmp(h + 6, "MM", 2)) return;
    if (tiff_16(&t, h + 8) != 42) return;
    uint32_t sub = 0;
    read_exif_folder(&t, tiff_32(&t, h + 10), info, &sub);
    if (sub) read_exif_folder(&t, sub, info, NULL);
}

/* ---- JPEG ---- */

uint64_t pf_image_coefficient_bytes(const pf_image_info *info)
{
    if (!info->multi_pass) return 0;
    uint32_t hmax = 1, vmax = 1;
    for (int c = 0; c < info->components; c++) {
        if (info->h_samp[c] > hmax) hmax = info->h_samp[c];
        if (info->v_samp[c] > vmax) vmax = info->v_samp[c];
    }
    uint64_t mcus = (uint64_t)((info->width + 8 * hmax - 1) / (8 * hmax)) *
                    ((info->height + 8 * vmax - 1) / (8 * vmax));
    uint64_t blocks = 0;
    for (int c = 0; c < info->components; c++)
        blocks += mcus * info->h_samp[c] * info->v_samp[c];
    return blocks * 64 * 2;
}

/* Memory the decoder needs besides the coefficients. Measured at under 1 MB
 * for 48 megapixels, see docs/large-photos.md. */
#define DECODER_BASE_BYTES (1024u * 1024u)

static pf_err probe_jpeg(window *w, size_t decode_memory, pf_image_info *info, pf_skip *why)
{
    uint32_t pos = 2;
    uint32_t junk = 0;
    bool have_frame = false;
    uint8_t b[20];

    /* Anything that does not fit in the file ends here. If the card failed
     * instead, the file itself may be fine. */
#define NEED(offset, n) do { if (!fetch(w, offset, b, n)) { *why = PF_SKIP_DAMAGED; return w->err; } } while (0)

    for (int segment = 0; segment < 2048; segment++) {
        NEED(pos, 2);
        while (b[0] != 0xFF || b[1] == 0xFF || b[1] == 0x00) {
            /* Padding between segments is allowed, a lot of it is not a photo. */
            if (++junk > 4096) { *why = PF_SKIP_DAMAGED; return PF_OK; }
            pos++;
            NEED(pos, 2);
        }
        uint8_t marker = b[1];
        pos += 2;
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;
        if (marker == 0xD8 || marker == 0xD9) break;

        NEED(pos, 2);
        uint32_t len = be16(b);
        if (len < 2 || len > w->src->size - pos) break;

        bool frame = marker >= 0xC0 && marker <= 0xCF &&
                     marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
        if (frame) {
            if (have_frame || len < 8) break;
            NEED(pos + 2, 6);
            uint8_t precision = b[0];
            info->height = (uint16_t)be16(b + 1);
            info->width = (uint16_t)be16(b + 3);
            info->components = b[5];
            if (len != 8 + 3u * info->components) break;
            if (marker > 0xC2 || precision != 8 ||
                (info->components != 1 && info->components != 3) ||
                /* A height of 0 means "told later", which no camera uses. */
                info->height == 0) {
                *why = PF_SKIP_UNSUPPORTED_JPEG;
                return PF_OK;
            }
            if (info->width == 0) break;
            NEED(pos + 8, 3u * info->components);
            for (int c = 0; c < info->components; c++) {
                info->h_samp[c] = b[c * 3 + 1] >> 4;
                info->v_samp[c] = b[c * 3 + 1] & 15;
                if (info->h_samp[c] < 1 || info->h_samp[c] > 4 ||
                    info->v_samp[c] < 1 || info->v_samp[c] > 4) {
                    *why = PF_SKIP_DAMAGED;
                    return PF_OK;
                }
            }
            info->progressive = marker == 0xC2;
            have_frame = true;
        } else if (marker == 0xE1) {
            read_exif(w, pos + 2, len - 2, info);
            if (w->err) return w->err;
        } else if (marker == 0xDA) {
            if (!have_frame || len < 3) break;
            NEED(pos + 2, 1);
            info->data_at = pos + len;
            info->multi_pass = info->progressive || b[0] < info->components;
            *why = PF_SKIP_NONE;
            if ((uint64_t)info->width * info->height > PF_MAX_PIXELS ||
                pf_image_coefficient_bytes(info) + DECODER_BASE_BYTES > decode_memory)
                *why = PF_SKIP_TOO_LARGE;
            return PF_OK;
        }
        pos += len;
    }
#undef NEED
    *why = PF_SKIP_DAMAGED;
    return PF_OK;
}

pf_err pf_image_probe(const pf_source *src, size_t decode_memory, pf_image_info *info, pf_skip *why)
{
    window w = { .src = src };
    uint8_t h[12];

    memset(info, 0, sizeof *info);
    info->orientation = 1;
    *why = PF_SKIP_DAMAGED;
    if (src->size < sizeof h) return PF_OK;
    if (!fetch(&w, 0, h, sizeof h)) return w.err;

    /* Phones and chat apps often save other types under a .jpg name. */
    if (h[0] == 0xFF && h[1] == 0xD8 && h[2] == 0xFF)
        return probe_jpeg(&w, decode_memory, info, why);
    if (!memcmp(h, "\x89PNG\r\n\x1a\n", 8)) {
        *why = PF_SKIP_PNG;
    } else if (!memcmp(h + 4, "ftyp", 4)) {
        static const char brands[][5] = { "heic", "heix", "heim", "heis", "hevc", "hevx", "mif1", "msf1" };
        *why = PF_SKIP_OTHER_TYPE;
        for (size_t i = 0; i < sizeof brands / sizeof *brands; i++)
            if (!memcmp(h + 8, brands[i], 4)) *why = PF_SKIP_HEIC;
    } else if (!memcmp(h, "GIF8", 4) || !memcmp(h, "RIFF", 4) || !memcmp(h, "BM", 2) ||
               !memcmp(h, "II*\0", 4) || !memcmp(h, "MM\0*", 4)) {
        *why = PF_SKIP_OTHER_TYPE;
    }
    return PF_OK;
}
