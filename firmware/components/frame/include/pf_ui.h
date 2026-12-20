/* The screens that are not photos: setting up, and telling what is wrong.
 *
 * Made for people who do not like computers. Each screen says one thing, in
 * large letters and plain words, and has as few buttons as possible.
 *
 * pf_ui_layout() turns a screen into a list of elements. Drawing and touch both
 * use that list, so what can be seen is what can be touched. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_draw.h"

typedef enum {
    PF_UI_PHOTOS,         /* no screen of ours, the slideshow runs */
    PF_UI_HELLO,
    PF_UI_WIFI_SEARCH,
    PF_UI_WIFI_LIST,
    PF_UI_WIFI_NAME,      /* keyboard, for a Wi-Fi that does not show its name */
    PF_UI_WIFI_PASSWORD,  /* keyboard */
    PF_UI_WIFI_JOINING,
    PF_UI_WIFI_WRONG,
    PF_UI_WIFI_SILENT,    /* the router does not answer */
    PF_UI_WIFI_JOINED,
    PF_UI_WIFI_BROKEN,    /* the Wi-Fi chip does not answer */
    PF_UI_PAIR,
    PF_UI_PAIRED,
    PF_UI_NO_PHOTOS,
    PF_UI_LOOKING,
    PF_UI_NO_CARD,
    PF_UI_CARD_TROUBLE,
    PF_UI_WRONG_CARD,
    PF_UI_ERASE,
    PF_UI_ERASING,
    PF_UI_ERASED,
    PF_UI_ERASE_FAILED,
    PF_UI_CARD_FULL,
    PF_UI_MENU,
    PF_UI_UPDATE,
    PF_UI_UPDATING,
    PF_UI_UPDATED,
    PF_UI_UPDATE_FAILED,
    PF_UI_COUNT
} pf_screen;

typedef enum {
    PF_ACT_NONE,
    PF_ACT_WIFI,        /* look for Wi-Fi */
    PF_ACT_LATER,       /* leave this screen without doing anything */
    PF_ACT_PICK,        /* value is the number in networks */
    PF_ACT_MORE,
    PF_ACT_UNLISTED,
    PF_ACT_LIST,        /* back to the list */
    PF_ACT_PASSWORD,    /* back to the keyboard */
    PF_ACT_KEY,         /* value is the character */
    PF_ACT_SHIFT,
    PF_ACT_SIGNS,
    PF_ACT_DELETE,
    PF_ACT_ENTER,
    PF_ACT_PAIR,
    PF_ACT_TURN,
    PF_ACT_ASK_ERASE,
    PF_ACT_ERASE,
    PF_ACT_KEEP,
    PF_ACT_INSTALL,
} pf_action;

/* A short name, such as "wifi-list", for the log, the tests and the pictures in docs/screens. */
const char *pf_ui_name(pf_screen screen);

#define PF_NETWORKS_MAX 40

typedef struct {
    char name[33];   /* raw bytes, as the router sends them */
    int8_t rssi;     /* strength, about -90 (weak) to -30 */
    bool locked;     /* needs a password */
} pf_network;

typedef struct {
    pf_screen screen;
    pf_network networks[PF_NETWORKS_MAX];
    int network_count, page;
    char wifi[33];       /* the chosen one, or the one that is joined */
    bool wifi_on;
    char typed[65];
    bool shift, signs;
    char code[7];        /* 6 digits for a phone */
    char link[54];       /* what the code to scan holds */
    char phone[65];      /* who just joined */
    char version[32];    /* of this program */
    char new_version[32];
    uint32_t found;      /* photos, while looking */
    int percent;
    uint32_t beat;       /* counts up, so that waiting can be seen */
    int pressed;         /* element under the finger, -1 for none */
} pf_ui;

typedef enum {
    PF_EL_TITLE, PF_EL_TEXT, PF_EL_NOTE, PF_EL_DIGITS, PF_EL_QR, PF_EL_ICON,
    PF_EL_BUTTON, PF_EL_ROW, PF_EL_KEY, PF_EL_FIELD, PF_EL_BAR, PF_EL_DOTS,
} pf_element_kind;

typedef enum { PF_PLAIN, PF_MAIN, PF_DANGER, PF_OFF } pf_look;

typedef struct {
    pf_element_kind kind;
    pf_look look;
    pf_action action;
    int value;
    int x, y, w, h;
    char text[160];
} pf_element;

#define PF_ELEMENTS_MAX 64

/* The elements of a screen of this size, and how many. */
int pf_ui_layout(const pf_ui *ui, int width, int height, pf_element out[PF_ELEMENTS_MAX]);
void pf_ui_draw(const pf_ui *ui, const pf_canvas *c);
/* The element that can be touched at this point, or -1. Copies it to *out. */
int pf_ui_hit(const pf_ui *ui, int width, int height, int x, int y, pf_element *out);

void pf_ui_show(pf_ui *ui, pf_screen screen);
/* Does what happens inside a screen: typing, next page. false if the caller has
 * to act. */
bool pf_ui_act(pf_ui *ui, const pf_element *e, int width, int height);

/* For the tests: true if the text of every element fits into it. */
bool pf_ui_fits(const pf_element *e);
