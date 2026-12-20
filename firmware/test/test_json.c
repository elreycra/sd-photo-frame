#include <stdlib.h>

#include "check.h"
#include "pf_json.h"

static bool accepts(const char *text)
{
    pf_json j;
    pf_json_init_mem(&j, text, strlen(text));
    return pf_json_skip(&j) && pf_json_end(&j);
}

static const char *string_of(const char *text, size_t cap, bool *cut)
{
    static char out[64];
    pf_json j;
    pf_json_init_mem(&j, text, strlen(text));
    return pf_json_string(&j, out, cap, cut) && pf_json_end(&j) ? out : "(error)";
}

/* Gives one byte at a time, so every token is split somewhere. */
static int drip(void *ctx, void *buf, size_t n)
{
    const char **p = ctx;
    if (!n || !**p) return 0;
    *(char *)buf = *(*p)++;
    return 1;
}

static pf_err collect(void *ctx, const void *buf, size_t n)
{
    strncat(ctx, buf, n);
    return PF_OK;
}

void test_json(void)
{
    static const char *const good[] = {
        "{}", "[]", " [ ] ", "null", "true", "-0", "12", "1.5e-3", "\"\"",
        "{\"a\":[1,{\"b\":null}],\"c\":\"d\"}", "[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]",
    };
    static const char *const bad[] = {
        "", "{", "[", "{]", "[}", "[1,]", "{\"a\":1,}", "{,}", "[,1]", "{\"a\"}", "{\"a\" 1}", "{a:1}",
        "01", "-", "1.", "1e", "+1", "tru", "nul", "[1 2]", "\"", "\"\\x\"", "\"\\u12\"", "\"\n\"",
        "\"\xff\"", "\"\xc0\x80\"", "\"\xed\xa0\x80\"", "\"\xf5\x80\x80\x80\"", "\"\xe2\x82\"",
        "{} {}", "[]x", "[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]",
    };
    for (size_t i = 0; i < sizeof good / sizeof *good; i++)
        if (!accepts(good[i])) { FAIL("should be accepted"); fprintf(stderr, "  %s\n", good[i]); }
        else CHECK(true);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
        if (accepts(bad[i])) { FAIL("should be refused"); fprintf(stderr, "  %s\n", bad[i]); }
        else CHECK(true);

    bool cut;
    CHECK_TEXT(string_of("\"a\\\"\\\\\\/\\n\\u00e9\"", 64, NULL), "a\"\\/\n\xc3\xa9");
    CHECK_TEXT(string_of("\"\\ud83c\\udf86\"", 64, NULL), "\xf0\x9f\x8e\x86");
    CHECK_TEXT(string_of("\"\\ud83cx\"", 64, NULL), "\xef\xbf\xbdx");       /* half a pair */
    CHECK_TEXT(string_of("\"x\\ud83c\"", 64, NULL), "x\xef\xbf\xbd");
    CHECK_TEXT(string_of("\"\\udf86\"", 64, NULL), "\xef\xbf\xbd");
    CHECK_TEXT(string_of("\"\\ud83c\\ud83c\\udf86\"", 64, NULL), "\xef\xbf\xbd\xf0\x9f\x8e\x86");
    CHECK_TEXT(string_of("\"a\\u0000b\"", 64, NULL), "a\xef\xbf\xbd" "b");  /* no hidden end */
    CHECK_TEXT(string_of("\"abcdef\"", 4, &cut), "abc");
    CHECK(cut);
    CHECK_TEXT(string_of("\"ab\xc3\xa9\"", 4, &cut), "ab");  /* never half a character */
    CHECK(cut);
    CHECK_TEXT(string_of("\"abc\"", 4, &cut), "abc");
    CHECK(!cut);

    pf_json j;
    int64_t v = 0;
    pf_json_init_mem(&j, "9223372036854775807", 19);
    CHECK(pf_json_int(&j, &v) && v == INT64_MAX);
    pf_json_init_mem(&j, "9223372036854775808", 19);
    CHECK(!pf_json_int(&j, &v));
    pf_json_init_mem(&j, "1.5", 3);
    CHECK(!pf_json_int(&j, &v));

    const char *text = "{\"name\":\"\xe2\x82\xac\",\"list\":[1,-22,333]}";
    char key[8], name[8] = "";
    int64_t sum = 0;
    pf_json_init(&j, drip, &text);
    CHECK(pf_json_object_begin(&j));
    while (pf_json_object_next(&j, key, sizeof key)) {
        if (!strcmp(key, "name")) pf_json_string(&j, name, sizeof name, NULL);
        else if (pf_json_array_begin(&j))
            while (pf_json_array_next(&j)) { pf_json_int(&j, &v); sum += v; }
    }
    CHECK(pf_json_end(&j));
    CHECK_TEXT(name, "\xe2\x82\xac");
    CHECK(sum == 312);

    char out[4096] = "", back[2048];
    pf_json_writer w;
    pf_jw_init(&w, collect, out);
    pf_jw_string(&w, "q\" b\\ nl\n \x01 \xc3\xa9 bad\xff");
    pf_jw_flush(&w);
    CHECK_TEXT(out, "\"q\\\" b\\\\ nl\\u000a \\u0001 \xc3\xa9 bad\xef\xbf\xbd\"");
    /* Longer than the writer's buffer. */
    char longer[1500];
    memset(longer, 'x', sizeof longer - 1);
    longer[sizeof longer - 1] = '\0';
    out[0] = '\0';
    pf_jw_init(&w, collect, out);
    pf_jw_string(&w, longer);
    CHECK_ERR(pf_jw_flush(&w), PF_OK);
    pf_json_init_mem(&j, out, strlen(out));
    CHECK(pf_json_string(&j, back, sizeof back, NULL) && !strcmp(back, longer));
}
