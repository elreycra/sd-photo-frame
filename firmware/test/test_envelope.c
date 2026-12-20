/* Runs every case in docs/test-vectors/envelope.json. */
#include <stdlib.h>

#include "check.h"
#include "pf_envelope.h"
#include "pf_json.h"

#define VECTORS "../../docs/test-vectors/envelope.json"

typedef struct {
    char name[64], expect[32], key[64], item[2048];
    char taken[64], caption[512], sender[128];
    bool has_meta;
} vector;

static int read_file(void *ctx, void *buf, size_t n) { return (int)fread(buf, 1, n, ctx); }

static size_t decode(const char *text, uint8_t *out, size_t cap)
{
    size_t n = 0;
    CHECK_ERR(pf_base64url_decode(text, strlen(text), out, cap, &n), PF_OK);
    return n;
}

static void read_vector(pf_json *j, vector *v)
{
    char key[16];
    memset(v, 0, sizeof *v);
    pf_json_object_begin(j);
    while (pf_json_object_next(j, key, sizeof key)) {
        bool cut = false;
        if (!strcmp(key, "name")) pf_json_string(j, v->name, sizeof v->name, &cut);
        else if (!strcmp(key, "expect")) pf_json_string(j, v->expect, sizeof v->expect, &cut);
        else if (!strcmp(key, "key")) pf_json_string(j, v->key, sizeof v->key, &cut);
        else if (!strcmp(key, "item")) pf_json_string(j, v->item, sizeof v->item, &cut);
        else if (!strcmp(key, "meta")) {
            v->has_meta = true;
            pf_json_object_begin(j);
            while (pf_json_object_next(j, key, sizeof key)) {
                if (!strcmp(key, "takenAt")) pf_json_string(j, v->taken, sizeof v->taken, &cut);
                else if (!strcmp(key, "caption")) pf_json_string(j, v->caption, sizeof v->caption, &cut);
                else if (!strcmp(key, "sender")) pf_json_string(j, v->sender, sizeof v->sender, &cut);
                else pf_json_skip(j);
            }
        } else pf_json_skip(j);
        CHECK(!cut);
    }
}

static void run_vector(const vector *v, const uint8_t *photo, size_t photo_len)
{
    uint8_t key[PF_KEY_SIZE];
    char key_text[PF_KEY_TEXT_SIZE];
    int before = check_failures;
    CHECK(decode(v->key, key, sizeof key) == sizeof key);
    CHECK(pf_base64url_encode(key, sizeof key, key_text, sizeof key_text) == 43);
    CHECK_TEXT(key_text, v->key);

    /* Exactly the right size, so the memory checker sees any step past it. */
    uint8_t whole[2048];
    size_t len = decode(v->item, whole, sizeof whole);
    uint8_t *item = malloc(len ? len : 1);
    memcpy(item, whole, len);

    pf_envelope e;
    pf_err err = pf_envelope_open(key, item, len, &e);
    CHECK_TEXT(pf_err_name(err), v->expect);
    CHECK((err == PF_OK) == v->has_meta);
    if (!err) {
        CHECK_TEXT(e.meta.taken, v->taken);
        CHECK_TEXT(e.meta.caption, v->caption);
        CHECK_TEXT(e.meta.sender, v->sender);
        CHECK(e.jpeg_len == photo_len && !memcmp(e.jpeg, photo, photo_len));
    } else {
        CHECK(!e.jpeg && !e.jpeg_len && !e.meta.caption[0] && !e.meta.sender[0]);
        /* Nothing decrypted may be left behind. */
        if (err == PF_ERR_AUTH || err == PF_ERR_BAD_FORMAT)
            for (size_t i = 13; i + 16 < len; i++)
                if (item[i]) { FAIL("wiped"); break; }
    }
    if (check_failures != before) fprintf(stderr, "  in test vector \"%s\"\n", v->name);
    free(item);
}

void test_envelope(void)
{
    FILE *f = fopen(VECTORS, "rb");
    CHECK(f != NULL);
    if (!f) return;
    static vector v;
    static char photo_text[2048];
    uint8_t photo[1024];
    size_t photo_len = 0;
    int count = 0;
    char key[16];
    pf_json j;
    pf_json_init(&j, read_file, f);
    pf_json_object_begin(&j);
    while (pf_json_object_next(&j, key, sizeof key)) {
        if (!strcmp(key, "photo")) {
            pf_json_string(&j, photo_text, sizeof photo_text, NULL);
            photo_len = decode(photo_text, photo, sizeof photo);
        } else if (!strcmp(key, "cases")) {
            pf_json_array_begin(&j);
            while (pf_json_array_next(&j)) {
                read_vector(&j, &v);
                run_vector(&v, photo, photo_len);
                count++;
            }
        } else pf_json_skip(&j);
    }
    CHECK(pf_json_end(&j));
    CHECK(count == 32);
    fclose(f);

    /* Rules of the frame that are not part of the shared format. */
    pf_envelope e;
    uint8_t *big = calloc(1, PF_ENVELOPE_MAX + 1);
    big[0] = 1;
    CHECK_ERR(pf_envelope_open(photo, big, PF_ENVELOPE_MAX + 1, &e), PF_ERR_TOO_LARGE);
    CHECK_ERR(pf_envelope_open(photo, big, PF_ENVELOPE_MAX, &e), PF_ERR_AUTH);
    free(big);

    pf_photo_meta m;
    char json[1400] = "{\"caption\":\"";
    for (int i = 0; i < 300; i++) strcat(json, "\xe2\x82\xac");  /* 900 bytes */
    strcat(json, "\"}");
    CHECK_ERR(pf_meta_parse(json, strlen(json), &m), PF_OK);
    CHECK(strlen(m.caption) == 498);  /* 166 whole characters */

    CHECK(pf_taken_valid("2028-02-29T00:00:00Z") && pf_taken_valid("2026-12-20T15:30:12"));
    CHECK(!pf_taken_valid("2026-02-29T00:00:00Z") && !pf_taken_valid("2026-12-20T24:00:00Z"));
    CHECK(!pf_taken_valid("2026-12-20") && !pf_taken_valid("") && !pf_taken_valid("2026-12-20T15:30:12+"));

    size_t n;
    uint8_t b[8];
    CHECK_ERR(pf_base64url_decode("", 0, b, sizeof b, &n), PF_OK);
    CHECK(n == 0);
    CHECK_ERR(pf_base64url_decode("AA==", 4, b, sizeof b, &n), PF_ERR_BAD_FORMAT);
    CHECK_ERR(pf_base64url_decode("A", 1, b, sizeof b, &n), PF_ERR_BAD_FORMAT);
    CHECK_ERR(pf_base64url_decode("AB", 2, b, sizeof b, &n), PF_ERR_BAD_FORMAT);  /* stray bits */
    CHECK_ERR(pf_base64url_decode("+/+/", 4, b, sizeof b, &n), PF_ERR_BAD_FORMAT);
    CHECK_ERR(pf_base64url_decode("-_-_", 4, b, 3, &n), PF_OK);
    CHECK_ERR(pf_base64url_decode("-_-_", 4, b, 2, &n), PF_ERR_TOO_LARGE);
}
