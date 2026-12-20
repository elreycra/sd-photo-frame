#include "pf_ui.h"

#include <stdio.h>
#include <string.h>

#include "pf_json.h"

/* The app uses the same accent, see app/shared/app-design.md. */
#define PAPER 0xF6F2EA
#define INK 0x23201C
#define SOFT_INK 0x5C564D
#define ACCENT 0x1F5F5B
#define ACCENT_DOWN 0x14403D
#define WHITE 0xFFFFFF
#define LINE 0xCFC7B8
#define KEY_DOWN 0xD9E6E4
#define RED 0xA5341F
#define RED_DOWN 0x74210F
#define GREY 0xE4DED2
#define GREY_INK 0x9A9386

enum { ICON_FRAME = 1, ICON_WIFI, ICON_CARD, ICON_PHONE, ICON_DONE, ICON_CAREFUL, ICON_NEW };

#define BUTTON_HEIGHT 112
#define GAP 24
#define ICON_SIZE 150

static const char *const names[PF_UI_COUNT] = {
    [PF_UI_PHOTOS] = "photos",
    [PF_UI_HELLO] = "hello", [PF_UI_WIFI_SEARCH] = "wifi-search", [PF_UI_WIFI_LIST] = "wifi-list",
    [PF_UI_WIFI_NAME] = "wifi-name", [PF_UI_WIFI_PASSWORD] = "wifi-password", [PF_UI_WIFI_JOINING] = "wifi-joining",
    [PF_UI_WIFI_WRONG] = "wifi-wrong-password", [PF_UI_WIFI_SILENT] = "wifi-no-answer", [PF_UI_WIFI_JOINED] = "wifi-joined",
    [PF_UI_WIFI_BROKEN] = "wifi-broken", [PF_UI_PAIR] = "add-phone", [PF_UI_PAIRED] = "phone-added",
    [PF_UI_NO_PHOTOS] = "no-photos", [PF_UI_LOOKING] = "looking", [PF_UI_NO_CARD] = "no-card",
    [PF_UI_CARD_TROUBLE] = "card-trouble", [PF_UI_WRONG_CARD] = "wrong-card", [PF_UI_ERASE] = "erase",
    [PF_UI_ERASING] = "erasing", [PF_UI_ERASED] = "erased", [PF_UI_ERASE_FAILED] = "erase-failed",
    [PF_UI_CARD_FULL] = "card-full", [PF_UI_MENU] = "menu", [PF_UI_UPDATE] = "update", [PF_UI_UPDATING] = "updating",
    [PF_UI_UPDATED] = "updated", [PF_UI_UPDATE_FAILED] = "update-failed",
};

const char *pf_ui_name(pf_screen screen) { return names[screen]; }

/* ---- building the list ---- */

typedef struct {
    pf_element *out;
    int n, w, h;
} page;

static pf_element *add(page *p, pf_element_kind kind, int x, int y, int w, int h, const char *text)
{
    if (p->n >= PF_ELEMENTS_MAX) return &p->out[PF_ELEMENTS_MAX - 1];
    pf_element *e = &p->out[p->n++];
    *e = (pf_element){ .kind = kind, .x = x, .y = y, .w = w, .h = h };
    snprintf(e->text, sizeof e->text, "%s", text ? text : "");
    return e;
}

static pf_size size_of(pf_element_kind kind)
{
    switch (kind) {
    case PF_EL_TITLE: return PF_TITLE;
    case PF_EL_NOTE: return PF_SMALL;
    case PF_EL_DIGITS: return PF_DIGITS;
    case PF_EL_BUTTON: case PF_EL_KEY: case PF_EL_ROW: return PF_BOLD;
    default: return PF_BODY;
    }
}

static int line_step(pf_size size) { return pf_line_height(size) * (size == PF_TITLE ? 100 : 112) / 100; }

static int text_height(pf_size size, const char *text, int width)
{
    int lines = 0;
    for (size_t next; *text; text += next) {
        pf_text_break(size, text, width, &next);
        lines++;
    }
    return lines * line_step(size);
}

/* Cuts a text that is too long for one line, and puts three dots at the end. */
static void shorten(char *text, size_t cap, pf_size size, int width)
{
    if (pf_text_width(size, text) <= width) return;
    size_t n = strlen(text);
    if (n > cap - 4) n = cap - 4;
    do {
        while (n && (text[n] & 0xC0) == 0x80) n--;
        strcpy(text + n, "…");
    } while (pf_text_width(size, text) > width && n--);
}

/* The narrowest lines that need no more room, so that the last line is not one
 * lonely word. */
static int balanced(pf_size size, const char *text, int width)
{
    int height = text_height(size, text, width), low = width / 2, high = width;
    while (high - low > 8) {
        int mid = (low + high) / 2;
        bool fits = text_height(size, text, mid) <= height;
        for (const char *t = text; fits && *t;) {
            size_t next, n = pf_text_break(size, t, mid, &next);
            fits = pf_text_width_n(size, t, n) <= mid;
            t += next;
        }
        if (fits) high = mid;
        else low = mid;
    }
    return high;
}

typedef struct { const char *text; pf_action action; pf_look look; } button;

/* Buttons at the bottom, next to each other, or on top of each other if they do
 * not fit. Returns where they begin. The one that is safe to press is last. */
static int add_buttons(page *p, const button *b, int n)
{
    if (!n) return p->h - 60;
    int widest = 300;
    for (int i = 0; i < n; i++) {
        int w = pf_text_width(PF_BOLD, b[i].text) + 100;
        if (w > widest) widest = w;
    }
    int bottom = p->h - 56;
    if (n * widest + (n - 1) * GAP <= p->w - 120) {
        int x = (p->w - n * widest - (n - 1) * GAP) / 2, y = bottom - BUTTON_HEIGHT;
        for (int i = 0; i < n; i++, x += widest + GAP) {
            pf_element *e = add(p, PF_EL_BUTTON, x, y, widest, BUTTON_HEIGHT, b[i].text);
            e->action = b[i].action;
            e->look = b[i].look;
        }
        return y;
    }
    int w = p->w - 160, y = bottom - n * BUTTON_HEIGHT - (n - 1) * GAP, top = y;
    for (int i = 0; i < n; i++, y += BUTTON_HEIGHT + GAP) {
        pf_element *e = add(p, PF_EL_BUTTON, 80, y, w, BUTTON_HEIGHT, b[i].text);
        e->action = b[i].action;
        e->look = b[i].look;
    }
    return top;
}

/* A picture, one title, one or two sentences, and buttons below. */
static void say(page *p, int icon, const char *title, const char *text, const button *b, int n)
{
    int wide = p->w - 160 > 1040 ? 1040 : p->w - 160, x = (p->w - wide) / 2;
    int bottom = add_buttons(p, b, n);
    int title_h = text_height(PF_TITLE, title, wide), text_h = text && *text ? text_height(PF_BODY, text, wide) : 0;
    int icon_h = icon ? ICON_SIZE + 36 : 0;
    int all = icon_h + title_h + (text_h ? 28 + text_h : 0);
    int y = (bottom - all) / 2;
    if (y < 40) y = 40;
    if (icon) {
        add(p, PF_EL_ICON, (p->w - ICON_SIZE) / 2, y, ICON_SIZE, ICON_SIZE, NULL)->value = icon;
        y += icon_h;
    }
    add(p, PF_EL_TITLE, x, y, wide, title_h, title);
    if (text_h) add(p, PF_EL_TEXT, x, y + title_h + 28, wide, text_h, text);
}

static void say_wait(page *p, const pf_ui *ui, int icon, const char *title, const char *text)
{
    say(p, icon, title, text, NULL, 0);
    add(p, PF_EL_DOTS, (p->w - 200) / 2, p->h - 130, 200, 40, NULL)->value = (int)(ui->beat % 3);
}

/* ---- the single screens ---- */

#define ROW_HEIGHT 96
#define ROW_STEP 106

static int rows_per_page(int height) { return (height - 150 - 190) / ROW_STEP; }

static int list_pages(const pf_ui *ui, int height)
{
    int rows = rows_per_page(height);
    return (ui->network_count + 1 + rows - 1) / rows;  /* one more for "not here" */
}

static void wifi_list(page *p, const pf_ui *ui)
{
    int wide = p->w - 160 > 1000 ? 1000 : p->w - 120, x = (p->w - wide) / 2, y = 150;
    int rows = rows_per_page(p->h), pages = list_pages(ui, p->h), from = ui->page % pages * rows;
    add(p, PF_EL_TITLE, 40, 40, p->w - 80, pf_line_height(PF_TITLE), "Choose your Wi-Fi");
    for (int i = from; i < from + rows && i <= ui->network_count; i++, y += ROW_STEP) {
        if (i == ui->network_count) {
            pf_element *e = add(p, PF_EL_ROW, x, y, wide, ROW_HEIGHT, "My Wi-Fi is not here");
            e->action = PF_ACT_UNLISTED;
            e->value = -1;
            break;
        }
        pf_element *e = add(p, PF_EL_ROW, x, y, wide, ROW_HEIGHT, ui->networks[i].name);
        e->action = PF_ACT_PICK;
        e->value = i;
    }
    button b[3] = { { "Back", PF_ACT_LATER, PF_PLAIN }, { "Look again", PF_ACT_WIFI, PF_PLAIN }, { "More", PF_ACT_MORE, PF_MAIN } };
    int n = pages > 1 ? 3 : 2, widths = 0, w[3];
    for (int i = 0; i < n; i++) widths += w[i] = pf_text_width(PF_BOLD, b[i].text) + 90;
    int bx = (p->w - widths - (n - 1) * GAP) / 2;
    for (int i = 0; i < n; i++) {
        pf_element *e = add(p, PF_EL_BUTTON, bx, p->h - 40 - BUTTON_HEIGHT, w[i], BUTTON_HEIGHT, b[i].text);
        e->action = b[i].action;
        e->look = b[i].look;
        bx += w[i] + GAP;
    }
}

static const char *const letters[4] = { "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm" };
static const char *const signs[4] = { "!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/", "?`~" };

static bool may_enter(const pf_ui *ui)
{
    return ui->screen == PF_UI_WIFI_NAME ? ui->typed[0] != '\0' : strlen(ui->typed) >= 8;
}

static void keyboard(page *p, const pf_ui *ui)
{
    char title[96], name[48];
    bool tall = p->h > p->w;
    snprintf(name, sizeof name, "%s", ui->wifi);
    shorten(name, sizeof name, PF_BODY, p->w - (tall ? 80 : 520));
    if (ui->screen == PF_UI_WIFI_NAME) snprintf(title, sizeof title, "Type the name of your Wi-Fi");
    else snprintf(title, sizeof title, "Type the password of%c%s", tall ? '\n' : ' ', name);
    int step = tall ? 124 : 104, gap = 8, key_h = step - gap, top = p->h - 5 * step - 8;
    int unit = (p->w - 24) / 10, left = (p->w - unit * 10) / 2;
    int field_h = 100, field_y = top - field_h - (tall ? 110 : 30);

    int title_h = (tall ? 2 : 1) * line_step(PF_BODY);
    add(p, PF_EL_TEXT, 40, tall ? field_y - 36 - title_h : 24, p->w - 80, title_h, title);
    add(p, PF_EL_FIELD, left + gap / 2, field_y, unit * 10 - gap, field_h, ui->typed);

    for (int r = 0; r < 4; r++) {
        const char *keys = (ui->signs ? signs : letters)[r];
        int n = (int)strlen(keys), y = top + r * step, x = (p->w - n * unit) / 2;
        for (int i = 0; i < n; i++) {
            char c = keys[i], text[2] = { c, 0 };
            if (ui->shift && !ui->signs && c >= 'a' && c <= 'z') text[0] = (char)(c - 32);
            pf_element *e = add(p, PF_EL_KEY, x + i * unit + gap / 2, y, unit - gap, key_h, text);
            e->action = PF_ACT_KEY;
            e->value = text[0];
        }
        if (r < 3) continue;
        int side = (p->w - 7 * unit) / 2 - left;  /* beside seven letters */
        if (!ui->signs) {
            pf_element *e = add(p, PF_EL_KEY, left + gap / 2, y, side - gap, key_h, "ABC");
            e->action = PF_ACT_SHIFT;
            if (ui->shift) e->look = PF_MAIN;
        }
        pf_element *e = add(p, PF_EL_KEY, p->w - left - side + gap / 2, y, side - gap, key_h, "Del");
        e->action = PF_ACT_DELETE;
    }
    int y = top + 4 * step;
    const struct { const char *text; pf_action action; int units, value; } last[4] = {
        { "Back", PF_ACT_LIST, 2, 0 }, { ui->signs ? "abc" : "!?#", PF_ACT_SIGNS, 2, 0 },
        { "Space", PF_ACT_KEY, 3, ' ' }, { ui->screen == PF_UI_WIFI_NAME ? "Next" : "Join", PF_ACT_ENTER, 3, 0 },
    };
    for (int i = 0, x = left; i < 4; x += last[i++].units * unit) {
        pf_element *e = add(p, PF_EL_KEY, x + gap / 2, y, last[i].units * unit - gap, key_h, last[i].text);
        e->action = last[i].action;
        e->value = last[i].value;
        if (e->action == PF_ACT_ENTER) {
            e->look = may_enter(ui) ? PF_MAIN : PF_OFF;
            if (!may_enter(ui)) e->action = PF_ACT_NONE;
        }
    }
}

static void pair(page *p, const pf_ui *ui)
{
    static const char text[] = "Open the SD Photo Frame app on your phone. Type these numbers, or scan the code.";
    char digits[16];
    snprintf(digits, sizeof digits, "%.3s %.3s", ui->code, ui->code + 3);
    const button b[] = { { "Done", PF_ACT_LATER, PF_PLAIN } };
    int bottom = add_buttons(p, b, 1), digits_h = pf_line_height(PF_DIGITS);
    if (p->w > p->h) {
        int side = 481, x = p->w - 70 - side, wide = x - 110;
        add(p, PF_EL_QR, x, 60, side, side, ui->link);
        int text_h = text_height(PF_BODY, text, wide), y = 52;
        add(p, PF_EL_TITLE, 70, y, wide, pf_line_height(PF_TITLE), "Add a phone");
        y += pf_line_height(PF_TITLE) + 16;
        add(p, PF_EL_TEXT, 70, y, wide, text_h, text);
        y += text_h + 8;
        add(p, PF_EL_DIGITS, 70, y, wide, digits_h, digits);
    } else {
        int side = 444, wide = p->w - 120, y = 60, text_h = text_height(PF_BODY, text, wide);
        add(p, PF_EL_TITLE, 60, y, wide, pf_line_height(PF_TITLE), "Add a phone");
        y += pf_line_height(PF_TITLE) + 24;
        add(p, PF_EL_TEXT, 60, y, wide, text_h, text);
        y += text_h + 20;
        add(p, PF_EL_DIGITS, 60, y, wide, digits_h, digits);
        y += digits_h + (bottom - y - digits_h - side) / 2;
        add(p, PF_EL_QR, (p->w - side) / 2, y, side, side, ui->link);
    }
}

static void menu(page *p, const pf_ui *ui)
{
    char wifi[80];
    if (ui->wifi_on) snprintf(wifi, sizeof wifi, "Wi-Fi: %s", ui->wifi);
    else snprintf(wifi, sizeof wifi, "Wi-Fi is not connected");
    shorten(wifi, sizeof wifi, PF_BOLD, (p->w > 900 ? 760 : p->w - 120) - 60);
    const button b[] = {
        { "Add a phone", PF_ACT_PAIR, PF_PLAIN }, { wifi, PF_ACT_WIFI, PF_PLAIN },
        { "Turn the picture", PF_ACT_TURN, PF_PLAIN }, { "Back to the photos", PF_ACT_LATER, PF_MAIN },
    };
    int wide = p->w > 900 ? 760 : p->w - 120, h = BUTTON_HEIGHT, all = 4 * h + 3 * GAP;
    int top = pf_line_height(PF_TITLE) + 60, y = top + (p->h - 70 - top - all) / 2;
    add(p, PF_EL_TITLE, 20, 40, p->w - 40, pf_line_height(PF_TITLE), "What would you like?");
    for (int i = 0; i < 4; i++, y += h + GAP) {
        pf_element *e = add(p, PF_EL_BUTTON, (p->w - wide) / 2, y, wide, h, b[i].text);
        e->action = b[i].action;
        e->look = b[i].look;
    }
    char note[64];
    snprintf(note, sizeof note, "Version %s", ui->version);
    add(p, PF_EL_NOTE, 40, p->h - 56, p->w - 80, pf_line_height(PF_SMALL), note);
}

int pf_ui_layout(const pf_ui *ui, int width, int height, pf_element out[PF_ELEMENTS_MAX])
{
    page page_ = { out, 0, width, height }, *p = &page_;
    char a[160];
#define SAY(icon, title, text, ...) do { \
        const button b_[] = { __VA_ARGS__ }; \
        say(p, icon, title, text, b_, (int)(sizeof b_ / sizeof *b_)); \
    } while (0)
    switch (ui->screen) {
    case PF_UI_HELLO:
        SAY(ICON_FRAME, "Hello!", "This is your photo frame. First we connect it to your Wi-Fi.",
            { "Not now", PF_ACT_LATER, PF_PLAIN }, { "Start", PF_ACT_WIFI, PF_MAIN });
        break;
    case PF_UI_WIFI_SEARCH:
        say_wait(p, ui, ICON_WIFI, "Looking for Wi-Fi", NULL);
        break;
    case PF_UI_WIFI_LIST: wifi_list(p, ui); break;
    case PF_UI_WIFI_NAME:
    case PF_UI_WIFI_PASSWORD: keyboard(p, ui); break;
    case PF_UI_WIFI_JOINING:
        snprintf(a, sizeof a, "Connecting to %s. This can take half a minute.", ui->wifi);
        say_wait(p, ui, ICON_WIFI, "One moment", a);
        break;
    case PF_UI_WIFI_WRONG:
        SAY(ICON_CAREFUL, "That password did not work", "Please check it and type it again. Large and small letters matter.",
            { "Other Wi-Fi", PF_ACT_LIST, PF_PLAIN }, { "Type again", PF_ACT_PASSWORD, PF_MAIN });
        break;
    case PF_UI_WIFI_SILENT:
        snprintf(a, sizeof a, "%s does not answer. Is the router switched on, and close enough?", ui->wifi);
        SAY(ICON_CAREFUL, "No connection", a,
            { "Other Wi-Fi", PF_ACT_LIST, PF_PLAIN }, { "Try again", PF_ACT_ENTER, PF_MAIN });
        break;
    case PF_UI_WIFI_JOINED:
        snprintf(a, sizeof a, "Your frame is connected to %s.", ui->wifi);
        SAY(ICON_DONE, "It works!", a, { "Next", PF_ACT_PAIR, PF_MAIN });
        break;
    case PF_UI_WIFI_BROKEN:
        SAY(ICON_CAREFUL, "Wi-Fi does not start", "Pull out the plug, wait ten seconds and plug it in again.",
            { "Back", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_PAIR: pair(p, ui); break;
    case PF_UI_PAIRED:
        snprintf(a, sizeof a, "%s can send photos now. They show up here.", ui->phone[0] ? ui->phone : "Your phone");
        SAY(ICON_DONE, "Welcome!", a, { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_NO_PHOTOS:
        SAY(ICON_FRAME, "No photos yet", "Send one from your phone and it shows up here.",
            { "Wi-Fi", PF_ACT_WIFI, PF_PLAIN }, { "Add a phone", PF_ACT_PAIR, PF_MAIN });
        break;
    case PF_UI_LOOKING:
        if (ui->found) snprintf(a, sizeof a, "%lu found so far.", (unsigned long)ui->found);
        else a[0] = '\0';
        say_wait(p, ui, ICON_CARD, "Looking for your photos", a);
        break;
    case PF_UI_NO_CARD:
        SAY(ICON_CARD, "Please put in the memory card", "Your photos are kept on it. The slot is at the back of the frame.",
            { "Wi-Fi", PF_ACT_WIFI, PF_PLAIN });
        break;
    case PF_UI_CARD_TROUBLE:
        SAY(ICON_CAREFUL, "The memory card does not answer", "Take it out and put it in again. If that does not help, try another card.",
            { "Wi-Fi", PF_ACT_WIFI, PF_PLAIN });
        break;
    case PF_UI_WRONG_CARD:
        SAY(ICON_CARD, "This card needs to be prepared", "The frame cannot use it yet. Preparing it erases everything on it.",
            { "Prepare this card", PF_ACT_ASK_ERASE, PF_PLAIN });
        break;
    case PF_UI_ERASE:
        SAY(ICON_CAREFUL, "Erase this card?", "Everything on it will be gone, and nobody can bring it back.",
            { "Yes, erase it", PF_ACT_ERASE, PF_DANGER }, { "No, keep it", PF_ACT_KEEP, PF_MAIN });
        break;
    case PF_UI_ERASING:
        say_wait(p, ui, ICON_CARD, "Erasing the card", "Please leave the card in and do not pull out the plug.");
        break;
    case PF_UI_ERASED:
        SAY(ICON_DONE, "The card is ready", "Photos can be saved on it now.", { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_ERASE_FAILED:
        SAY(ICON_CAREFUL, "That did not work", "The card could not be prepared. Please try another card.",
            { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_CARD_FULL:
        SAY(ICON_CARD, "The card is full", "New photos do not fit any more. Delete some in the app, or use a larger card.",
            { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_MENU: menu(p, ui); break;
    case PF_UI_UPDATE:
        snprintf(a, sizeof a, "Version %s is on the card. Installing it takes a few minutes. Your photos stay.", ui->new_version);
        SAY(ICON_NEW, "New software for your frame", a,
            { "Not now", PF_ACT_LATER, PF_PLAIN }, { "Install", PF_ACT_INSTALL, PF_MAIN });
        break;
    case PF_UI_UPDATING:
        say(p, ICON_NEW, "Installing", "Please do not pull out the plug. The frame starts again by itself.", NULL, 0);
        add(p, PF_EL_BAR, (width - 600) / 2, height - 130, 600, 36, NULL)->value = ui->percent;
        break;
    case PF_UI_UPDATED:
        snprintf(a, sizeof a, "It now has version %s.", ui->version);
        SAY(ICON_DONE, "Your frame is up to date", a, { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    case PF_UI_UPDATE_FAILED:
        SAY(ICON_CAREFUL, "The new software did not work", "The frame went back to the old one. Nothing is lost.",
            { "Okay", PF_ACT_LATER, PF_MAIN });
        break;
    default: break;
    }
#undef SAY
    return page_.n;
}

/* ---- drawing ---- */

static void draw_lines(const pf_canvas *c, const pf_element *e, pf_size size, pf_colour colour, bool centred)
{
    int y = e->y, width = centred ? balanced(size, e->text, e->w) : e->w;
    for (const char *t = e->text; *t;) {
        size_t next, n = pf_text_break(size, t, width, &next);
        int w = pf_text_width_n(size, t, n);
        pf_text_n(c, size, centred ? e->x + (e->w - w) / 2 : e->x, y, t, n, colour);
        y += line_step(size);
        t += next;
    }
}

/* The middle of the letters is a bit above the middle of the line. */
static void draw_centred(const pf_canvas *c, const pf_element *e, pf_size size, pf_colour colour)
{
    pf_text(c, size, e->x + (e->w - pf_text_width(size, e->text)) / 2, e->y + (e->h - pf_line_height(size)) / 2, e->text, colour);
}

static void draw_bars(const pf_canvas *c, int x, int y, int rssi)
{
    int full = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) pf_fill_round(c, x + i * 16, y + 36 - 12 * i, 11, 12 + 12 * i, 3, i < full ? ACCENT : LINE);
}

static void draw_icon(const pf_canvas *c, const pf_element *e)
{
    float x = (float)e->x, y = (float)e->y;
    switch (e->value) {
    case ICON_FRAME:
        pf_fill_round(c, e->x, e->y + 14, 150, 122, 12, ACCENT);
        pf_fill(c, e->x + 16, e->y + 30, 118, 90, WHITE);
        pf_disc(c, x + 104, y + 56, 11, 0xE0A33A);
        pf_stroke(c, x + 34, y + 104, x + 62, y + 70, 12, ACCENT);
        pf_stroke(c, x + 62, y + 70, x + 88, y + 104, 12, ACCENT);
        pf_stroke(c, x + 84, y + 98, x + 98, y + 84, 12, ACCENT);
        pf_stroke(c, x + 98, y + 84, x + 114, y + 104, 12, ACCENT);
        break;
    case ICON_WIFI:
        for (int i = 0; i < 4; i++) pf_fill_round(c, e->x + 10 + i * 35, e->y + 100 - i * 28, 25, 36 + i * 28, 7, ACCENT);
        break;
    case ICON_CARD:
        pf_fill_round(c, e->x + 24, e->y + 8, 102, 134, 14, ACCENT);
        for (int i = 0; i < 34; i++) pf_fill(c, e->x + 126 - 34 + i, e->y + 8, 1, i, PAPER);
        for (int i = 0; i < 3; i++) pf_fill_round(c, e->x + 40 + i * 20, e->y + 22, 11, 34, 4, WHITE);
        break;
    case ICON_PHONE:
        pf_fill_round(c, e->x + 36, e->y + 4, 78, 142, 14, ACCENT);
        pf_fill(c, e->x + 45, e->y + 20, 60, 104, WHITE);
        break;
    case ICON_DONE:
        pf_disc(c, x + 75, y + 75, 70, ACCENT);
        pf_stroke(c, x + 46, y + 78, x + 67, y + 100, 13, WHITE);
        pf_stroke(c, x + 67, y + 100, x + 106, y + 54, 13, WHITE);
        break;
    case ICON_CAREFUL:
        pf_disc(c, x + 75, y + 75, 70, 0xD98E2B);
        pf_stroke(c, x + 75, y + 40, x + 75, y + 82, 14, WHITE);
        pf_disc(c, x + 75, y + 109, 8.5f, WHITE);
        break;
    case ICON_NEW:
        pf_disc(c, x + 75, y + 75, 70, ACCENT);
        pf_stroke(c, x + 75, y + 40, x + 75, y + 104, 13, WHITE);
        pf_stroke(c, x + 48, y + 80, x + 75, y + 107, 13, WHITE);
        pf_stroke(c, x + 102, y + 80, x + 75, y + 107, 13, WHITE);
        break;
    default: break;
    }
}

static void draw_box(const pf_canvas *c, const pf_element *e, bool down)
{
    int radius = e->kind == PF_EL_KEY ? 12 : 20;
    pf_colour fill = WHITE, ink = INK;
    switch (e->look) {
    case PF_MAIN: fill = down ? ACCENT_DOWN : ACCENT; ink = WHITE; break;
    case PF_DANGER: fill = down ? RED_DOWN : RED; ink = WHITE; break;
    case PF_OFF: fill = GREY; ink = GREY_INK; break;
    default:
        pf_fill_round(c, e->x, e->y, e->w, e->h, radius, LINE);
        pf_fill_round(c, e->x + 2, e->y + 2, e->w - 4, e->h - 4, radius - 2, down ? KEY_DOWN : WHITE);
        break;
    }
    if (e->look != PF_PLAIN) pf_fill_round(c, e->x, e->y, e->w, e->h, radius, fill);
    if (e->kind != PF_EL_ROW) draw_centred(c, e, PF_BOLD, ink);
}

/* The longest end of the text that fits, so that the last letters can be seen. */
static const char *tail(pf_size size, const char *text, int width)
{
    while (pf_text_width(size, text) > width) {
        size_t n = pf_utf8_length((const uint8_t *)text, strlen(text));
        text += n ? n : 1;
    }
    return text;
}

static void draw_row(const pf_canvas *c, const pf_ui *ui, const pf_element *e)
{
    int right = e->x + e->w - 100, y = e->y + (e->h - pf_line_height(PF_BOLD)) / 2, x = e->x + 32;
    const pf_network *n = e->value >= 0 ? &ui->networks[e->value] : NULL;
    if (n) {
        draw_bars(c, right, e->y + (e->h - 48) / 2, n->rssi);
        if (!n->locked) {
            static const char open[] = "no password";
            right -= pf_text_width(PF_SMALL, open) + 24;
            pf_text(c, PF_SMALL, right, e->y + (e->h - pf_line_height(PF_SMALL)) / 2, open, SOFT_INK);
        }
    }
    size_t next, fits = strlen(e->text);
    if (pf_text_width(PF_BOLD, e->text) > right - x - 40) {
        /* Cut in the middle of a word if it must be. */
        fits = 0;
        for (size_t k = 0; e->text[k]; k = next) {
            next = k + 1;
            while ((e->text[next] & 0xC0) == 0x80) next++;
            if (pf_text_width_n(PF_BOLD, e->text, next) > right - x - 90) break;
            fits = next;
        }
        pf_text(c, PF_BOLD, x + pf_text_width_n(PF_BOLD, e->text, fits), y, "…", INK);
    }
    pf_text_n(c, PF_BOLD, x, y, e->text, fits, INK);
}

void pf_ui_draw(const pf_ui *ui, const pf_canvas *c)
{
    static pf_element e[PF_ELEMENTS_MAX];
    int n = pf_ui_layout(ui, c->width, c->height, e);
    pf_fill(c, 0, 0, c->width, c->height, PAPER);
    for (int i = 0; i < n; i++) {
        bool down = i == ui->pressed;
        switch (e[i].kind) {
        case PF_EL_TITLE: draw_lines(c, &e[i], PF_TITLE, INK, ui->screen != PF_UI_PAIR || c->width < c->height); break;
        case PF_EL_TEXT: draw_lines(c, &e[i], PF_BODY, SOFT_INK, ui->screen != PF_UI_PAIR || c->width < c->height); break;
        case PF_EL_NOTE: draw_centred(c, &e[i], PF_SMALL, SOFT_INK); break;
        case PF_EL_DIGITS:
            if (c->width < c->height) draw_centred(c, &e[i], PF_DIGITS, ACCENT);
            else pf_text(c, PF_DIGITS, e[i].x - 6, e[i].y, e[i].text, ACCENT);
            break;
        case PF_EL_QR: pf_qr(c, e[i].x, e[i].y, e[i].w, e[i].text); break;
        case PF_EL_ICON: draw_icon(c, &e[i]); break;
        case PF_EL_BUTTON: case PF_EL_KEY: draw_box(c, &e[i], down); break;
        case PF_EL_ROW: draw_box(c, &e[i], down); draw_row(c, ui, &e[i]); break;
        case PF_EL_FIELD: {
            pf_fill_round(c, e[i].x, e[i].y, e[i].w, e[i].h, 12, ACCENT);
            pf_fill_round(c, e[i].x + 3, e[i].y + 3, e[i].w - 6, e[i].h - 6, 10, WHITE);
            const char *t = tail(PF_BODY, e[i].text, e[i].w - 60);
            int y = e[i].y + (e[i].h - pf_line_height(PF_BODY)) / 2, w = pf_text_width(PF_BODY, t);
            pf_text(c, PF_BODY, e[i].x + 24, y, t, INK);
            pf_fill(c, e[i].x + 26 + w, e[i].y + 24, 3, e[i].h - 48, ACCENT);
            break;
        }
        case PF_EL_BAR:
            pf_fill_round(c, e[i].x, e[i].y, e[i].w, e[i].h, e[i].h / 2, GREY);
            pf_fill_round(c, e[i].x, e[i].y, e[i].h + (e[i].w - e[i].h) * e[i].value / 100, e[i].h, e[i].h / 2, ACCENT);
            break;
        case PF_EL_DOTS:
            for (int k = 0; k < 3; k++)
                pf_disc(c, (float)(e[i].x + 40 + 60 * k), (float)(e[i].y + 20), 13, k == e[i].value ? ACCENT : LINE);
            break;
        }
    }
}

/* ---- touch ---- */

int pf_ui_hit(const pf_ui *ui, int width, int height, int x, int y, pf_element *out)
{
    static pf_element e[PF_ELEMENTS_MAX];
    int n = pf_ui_layout(ui, width, height, e);
    for (int i = 0; i < n; i++) {
        /* Keys have no dead gaps between them. */
        int more = e[i].kind == PF_EL_KEY ? 4 : 0;
        if (!e[i].action || x < e[i].x - more || x >= e[i].x + e[i].w + more || y < e[i].y - more || y >= e[i].y + e[i].h + more) continue;
        *out = e[i];
        return i;
    }
    return -1;
}

void pf_ui_show(pf_ui *ui, pf_screen screen)
{
    ui->screen = screen;
    ui->pressed = -1;
    ui->beat = 0;
    if (screen == PF_UI_WIFI_LIST) ui->page = 0;
}

bool pf_ui_act(pf_ui *ui, const pf_element *e, int width, int height)
{
    (void)width;
    size_t n = strlen(ui->typed);
    switch (e->action) {
    case PF_ACT_KEY:
        if (n < sizeof ui->typed - 1 && (ui->screen != PF_UI_WIFI_NAME || n < 32)) {
            ui->typed[n] = (char)e->value;
            ui->typed[n + 1] = '\0';
        }
        ui->shift = false;
        return true;
    case PF_ACT_DELETE:
        if (n) ui->typed[n - 1] = '\0';
        return true;
    case PF_ACT_SHIFT: ui->shift = !ui->shift; return true;
    case PF_ACT_SIGNS: ui->signs = !ui->signs; return true;
    case PF_ACT_MORE: ui->page = (ui->page + 1) % list_pages(ui, height); return true;
    default: return false;
    }
}

bool pf_ui_fits(const pf_element *e)
{
    if (e->kind == PF_EL_FIELD || e->kind == PF_EL_ROW || e->kind == PF_EL_QR || !e->text[0]) return true;
    pf_size size = size_of(e->kind);
    if (e->kind == PF_EL_TITLE || e->kind == PF_EL_TEXT) {
        for (const char *t = e->text; *t;) {
            size_t next, n = pf_text_break(size, t, e->w, &next);
            if (pf_text_width_n(size, t, n) > e->w) return false;
            t += next;
        }
        return text_height(size, e->text, e->w) <= e->h;
    }
    return pf_text_width(size, e->text) <= e->w - (e->kind == PF_EL_BUTTON ? 40 : 0) && pf_line_height(size) <= e->h + 10;
}
