/* The ESP32-P4's card controller in memory, with a card on slot 0 and the Wi-Fi
 * chip on slot 1, under ESP-IDF's own driver.
 *
 * Wi-Fi can do something at every moment at which the driver talks to the
 * controller, waits, or leaves a part that may not be interrupted. It does what
 * Espressif's ESP-Hosted does: sleep until the chip's interrupt, without a time
 * limit, then fetch the data.
 *
 * Not copied: a controller that stays stuck after a broken off transfer. ESP-IDF
 * v6.0.3 does not recover from that, see ../../docs/wifi-and-card.md. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CARD_SECTORS (70 * 1024)

/* The card. NULL is an empty slot. */
extern uint8_t *card_in_slot;
/* Pull the card out at this moment, 0 for never. */
extern long pull_at;
extern long card_writes;
extern int card_khz;  /* the clock at its last command */
/* The card hangs and does not answer, until it was without power for a while. */
extern bool card_stuck;
/* How often the card was without power for long enough, and how often the supply
 * of its lines was set too low. */
extern long power_ups, wrong_voltage;

/* The Wi-Fi chip speaks up at this moment, and then every so many moments.
 * 0 for never. */
extern long speak_at, speak_every;
extern bool wifi_sends;  /* the frame sends whenever it can */

extern long moments;     /* since pretend_reset */
extern long wifi_spoken, wifi_fetched, wifi_sent, wifi_errors, wrong_clock, card_too_fast;

void pretend_reset(void);
bool wifi_start(void);
/* Wi-Fi still works in both directions and did not miss anything. */
bool wifi_alive(void);
