/* Draws every screen in both directions, checks that all text fits and that
 * everything can be touched, and saves the pictures for the guide:
 *
 *   build/screens ../docs/screens */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pf_ui.h"
#include "png.h"

int check_count, check_failures;

static uint16_t pixels[800 * 1280], other[800 * 1280];

static pf_ui example(pf_screen screen)
{
    pf_ui ui = {
        .networks = { { "Home", -48, true }, { "Garcia family", -60, true }, { "Library guests", -68, false },
                      { "TP-Link_4F2A", -74, true }, { "Café Zoë", -81, true }, { "DIRECT-printer", -84, true } },
        .network_count = 6, .wifi = "Home", .wifi_on = true, .code = "482915", .link = "http://photoframe.local/#c=482915",
        .phone = "Ana's phone", .version = "0.9.0", .new_version = "1.0.0", .found = 1234, .percent = 60,
    };
    pf_ui_show(&ui, screen);
    if (screen == PF_UI_WIFI_PASSWORD) strcpy(ui.typed, "Sunflower7");
    ui.beat = 1;
    return ui;
}

/* Long and strange texts, as they can come from outside. */
static pf_ui worst(pf_screen screen)
{
    pf_ui ui = example(screen);
    memset(ui.wifi, 'W', 32);
    memset(ui.typed, '@', 64);
    memset(ui.phone, 'M', 64);
    ui.phone[64] = ui.typed[64] = ui.wifi[32] = '\0';
    for (int i = 0; i < PF_NETWORKS_MAX; i++) {
        memset(&ui.networks[i], 0, sizeof ui.networks[i]);
        memset(ui.networks[i].name, i % 3 ? 'W' : 0xE9, 32);
    }
    ui.network_count = PF_NETWORKS_MAX;
    ui.found = 4000000000u;
    strcpy(ui.version, "10.20.30-something-longer-0000");
    strcpy(ui.new_version, "10.20.30-something-longer-0000");
    return ui;
}

static void look_at(const pf_ui *ui, int w, int h, const char *name)
{
    static pf_element e[PF_ELEMENTS_MAX];
    int n = pf_ui_layout(ui, w, h, e);
    CHECK(n > 0 && n < PF_ELEMENTS_MAX);
    for (int i = 0; i < n; i++) {
        bool good = e[i].x >= 0 && e[i].y >= 0 && e[i].w > 0 && e[i].h > 0 && e[i].x + e[i].w <= w && e[i].y + e[i].h <= h;
        check_count++;
        if (!good || !pf_ui_fits(&e[i])) {
            check_failures++;
            printf("FAILED %s %dx%d, element %d \"%s\": %d,%d %dx%d %s\n", name, w, h, i, e[i].text, e[i].x, e[i].y,
                   e[i].w, e[i].h, good ? "text too long" : "outside the screen");
        }
        for (int k = 0; k < i; k++) {
            bool apart = e[i].x >= e[k].x + e[k].w || e[k].x >= e[i].x + e[i].w || e[i].y >= e[k].y + e[k].h || e[k].y >= e[i].y + e[i].h;
            check_count++;
            if (!apart) {
                check_failures++;
                printf("FAILED %s %dx%d: \"%s\" lies over \"%s\"\n", name, w, h, e[i].text, e[k].text);
            }
        }
        if (!e[i].action) continue;
        /* A finger pad is about 10 mm, and the screen has 5.9 pixels per mm. */
        CHECK(e[i].h >= 88 && e[i].w >= 60);
        pf_element hit;
        CHECK(pf_ui_hit(ui, w, h, e[i].x + e[i].w / 2, e[i].y + e[i].h / 2, &hit) == i && hit.action == e[i].action);
    }
}

int main(int argc, char **argv)
{
    static const pf_panel panel = { 800, 1280, 90, 180 };
    for (int s = PF_UI_PHOTOS + 1; s < PF_UI_COUNT; s++) {
        for (int hangs = 0; hangs < 2; hangs++) {
            pf_canvas c = pf_canvas_of(pixels, &panel, (pf_hangs)hangs);
            pf_ui ui = example((pf_screen)s), bad = worst((pf_screen)s);
            look_at(&ui, c.width, c.height, pf_ui_name((pf_screen)s));
            look_at(&bad, c.width, c.height, pf_ui_name((pf_screen)s));
            pf_ui_draw(&bad, &c);
            for (int page = 0; s == PF_UI_WIFI_LIST && page < 12; page++) {
                bad.page = page;
                look_at(&bad, c.width, c.height, pf_ui_name((pf_screen)s));
            }
            pf_ui_draw(&ui, &c);
            /* Turned or not, the picture is the same. */
            static const pf_panel straight = { 1280, 800, 0, 270 };
            pf_canvas d = pf_canvas_of(other, &straight, (pf_hangs)hangs);
            pf_ui_draw(&ui, &d);
            int wrong = 0;
            for (int y = 0; y < c.height; y++)
                for (int x = 0; x < c.width; x++)
                    wrong += c.origin[x * c.right + y * c.down] != d.origin[x * d.right + y * d.down];
            CHECK(c.width == d.width && c.height == d.height && wrong == 0);
            if (argc > 1) {
                char path[300];
                snprintf(path, sizeof path, "%s/%s-%s.png", argv[1], pf_ui_name((pf_screen)s), pf_hangs_name((pf_hangs)hangs));
                CHECK(save_png(path, &c));
            }
            if (s == PF_UI_WIFI_PASSWORD && argc > 1 && !hangs) {
                ui.signs = true;
                pf_ui_draw(&ui, &c);
                char path[300];
                snprintf(path, sizeof path, "%s/wifi-password-signs-landscape.png", argv[1]);
                CHECK(save_png(path, &c));
            }
        }
    }
    printf("%-34s %s (%d checks)\n", "every screen, both directions", check_failures ? "FAILED" : "ok", check_count);
    return check_failures != 0;
}
