#include "pretend_sdmmc.h"

#include <stdio.h>

#include "board.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_intr_alloc.h"
#include "esp_private/sd_host_private.h"
#include "esp_timer.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "hal/sdmmc_ll.h"
#include "sd_protocol_defs.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"

#define SECTOR 512

sdmmc_dev_t SDMMC;
hp_sys_clkrst_dev_t HP_SYS_CLKRST;
lp_aonclkrst_dev_t LP_AON_CLKRST;

int show_log;
uint8_t *card_in_slot;
long pull_at, card_writes, speak_at, speak_every, moments;
long wifi_spoken, wifi_fetched, wifi_sent, wifi_errors, wrong_clock, card_too_fast;
long power_ups, wrong_voltage;
int card_khz;
bool wifi_sends, card_stuck;
uint64_t pull_ups;

static sd_host_sdmmc_ctlr_t *ctlr;
static intr_handler_t handler;
static uint32_t raw, mask, dma;
static int no_interrupts;  /* how deep in a part that may not be interrupted */
static bool in_handler, app_command;
static bool wifi_on, wifi_asleep, wifi_busy, wifi_has_data;
static bool supply_on, high_speed;
static uint32_t supply_off_ms;
static int pin_mode[64], pin_level[64];

static void moment(void);

/* ---- the card's power switch and lines ---- */

/* Lines that are up feed the card, so off is only off when they are down. */
static bool switched_off(void)
{
    static const int lines[] = { PF_SD_CLK, PF_SD_CMD, PF_SD_D0, PF_SD_D1, PF_SD_D2, PF_SD_D3 };
    if (!supply_on || pin_mode[PF_SD_POWER_SWITCH] != GPIO_MODE_OUTPUT || !pin_level[PF_SD_POWER_SWITCH]) return false;
    for (int i = 0; i < 6; i++)
        if (pin_mode[lines[i]] != GPIO_MODE_OUTPUT_OD || pin_level[lines[i]]) return false;
    return true;
}
esp_err_t gpio_set_level(int pin, int level)
{
    if (pin == PF_SD_POWER_SWITCH && !level && pin_level[pin]) {
        if (supply_off_ms >= 100) {
            card_stuck = false;
            power_ups++;
        }
        supply_off_ms = 0;
    }
    pin_level[pin] = level;
    return ESP_OK;
}
esp_err_t gpio_set_direction(int pin, int mode) { pin_mode[pin] = mode; return ESP_OK; }
esp_err_t gpio_reset_pin(int pin)
{
    pull_ups &= ~(1ull << pin);
    pin_mode[pin] = 0;
    return ESP_OK;
}

/* ---- queues and locks ---- */

struct pretend_queue { unsigned size, room, count, first; uint8_t items[]; };

QueueHandle_t xQueueCreateWithCaps(unsigned items, unsigned size, unsigned caps)
{
    (void)caps;
    QueueHandle_t q = calloc(1, sizeof *q + (size_t)items * size);
    q->size = size;
    q->room = items;
    return q;
}
SemaphoreHandle_t xSemaphoreCreateBinaryWithCaps(unsigned caps) { return xQueueCreateWithCaps(1, 0, caps); }
SemaphoreHandle_t xSemaphoreCreateMutexWithCaps(unsigned caps)
{
    SemaphoreHandle_t s = xQueueCreateWithCaps(1, 0, caps);
    s->count = 1;
    return s;
}
void vQueueDeleteWithCaps(QueueHandle_t q) { free(q); }
void vSemaphoreDeleteWithCaps(SemaphoreHandle_t s) { free(s); }

static int put(QueueHandle_t q, const void *from)
{
    if (q->count == q->room) return pdFALSE;
    if (q->size) memcpy(q->items + (size_t)((q->first + q->count) % q->room) * q->size, from, q->size);
    q->count++;
    return pdTRUE;
}
static int take(QueueHandle_t q, void *to)
{
    if (!q->count) return pdFALSE;
    if (q->size) memcpy(to, q->items + (size_t)q->first * q->size, q->size);
    q->first = (q->first + 1) % q->room;
    q->count--;
    return pdTRUE;
}
int xQueueSendFromISR(QueueHandle_t q, const void *from, int *woken) { (void)woken; return put(q, from); }
int xSemaphoreGiveFromISR(SemaphoreHandle_t s, int *woken) { (void)woken; return put(s, NULL); }
int xQueueReceive(QueueHandle_t q, void *to, TickType_t wait)
{
    moment();
    (void)wait;  /* nobody else can fill it any more, so this is a time-out */
    return take(q, to);
}
int xSemaphoreTake(SemaphoreHandle_t s, TickType_t wait)
{
    moment();
    int ok = take(s, NULL);
    if (!ok && wait == portMAX_DELAY) {
        fprintf(stderr, "a task waits for ever\n");
        abort();
    }
    return ok;
}
int xSemaphoreGive(SemaphoreHandle_t s)
{
    int ok = put(s, NULL);
    moment();
    return ok;
}
void vTaskDelay(TickType_t ticks)
{
    if (switched_off()) supply_off_ms += ticks;
    moment();
}
int64_t esp_timer_get_time(void) { static int64_t now; return now += 10; }

/* ---- interrupts ---- */

esp_err_t esp_intr_alloc(int source, int flags, intr_handler_t h, void *arg, intr_handle_t *out)
{
    (void)source, (void)flags;
    handler = h;
    ctlr = arg;
    *out = (intr_handle_t)&handler;
    return ESP_OK;
}
esp_err_t esp_intr_free(intr_handle_t h)
{
    (void)h;
    handler = NULL;
    ctlr = NULL;
    return ESP_OK;
}

static void interrupt(void)
{
    for (int i = 0; i < 4 && handler && !no_interrupts && !in_handler && ((raw & mask) || dma); i++) {
        in_handler = true;
        handler(ctlr);
        in_handler = false;
    }
}
void critical(int change)
{
    if (in_handler) return;
    no_interrupts += change;
    if (!no_interrupts) { interrupt(); moment(); }
}
uint32_t pretend_status(void) { return raw & mask; }
void pretend_clear(uint32_t bits) { raw &= ~bits; }
void pretend_enable(uint32_t bits, bool on)
{
    mask = on ? mask | bits : mask & ~bits;
    interrupt();
}
uint32_t pretend_dma_status(void) { return dma; }
void pretend_clear_dma(uint32_t bits) { dma &= ~bits; }

static void event(uint32_t bits) { raw |= bits; interrupt(); }

/* ---- what is on the two slots ---- */

static bool transfer(bool to_card, uint8_t *there, size_t size, int pulled_after)
{
    sdmmc_desc_t *d = ctlr->dma_desc;
    for (size_t done = 0; done < size;) {
        if (pulled_after-- == 0 || !d || !d->owned_by_idmac) return false;
        size_t n = d->buffer1_size;
        sdmmc_desc_t *next = d->last_descriptor ? NULL : d->next_desc_ptr;
        if (to_card) memcpy(there + done, d->buffer1_ptr, n);
        else memcpy(d->buffer1_ptr, there + done, n);
        done += n;
        d->owned_by_idmac = 0;
        dma |= SDMMC_LL_EVENT_DMA_NI | (to_card ? SDMMC_LL_EVENT_DMA_TI : SDMMC_LL_EVENT_DMA_RI);
        interrupt();
        d = next;
    }
    return true;
}

/* A card of the SD 2.0 kind, up to 50 MHz after it is told to. False if it does
 * not answer. */
static bool card_answers(int opcode, bool app, uint32_t arg, uint32_t resp[4])
{
    if (!card_in_slot || card_stuck) return false;
    if (!supply_on || pin_level[PF_SD_POWER_SWITCH]) return false;
    memset(resp, 0, 4 * sizeof *resp);
    resp[0] = MMC_R1_READY_FOR_DATA | 4u << 9 | (opcode == MMC_APP_CMD ? MMC_R1_APP_CMD : 0);
    switch (opcode) {
    case MMC_GO_IDLE_STATE: high_speed = false; break;
    case SD_IO_SEND_OP_COND: case SD_IO_RW_DIRECT: return false;  /* only for chips like the one with Wi-Fi */
    case SD_SEND_IF_COND: resp[0] = arg & 0xfff; break;
    case SD_APP_OP_COND: resp[0] = 1u << 31 | 1u << 30 | 0xff8000; return app;
    case SD_SEND_RELATIVE_ADDR: resp[0] = 0x1234u << 16; break;
    case MMC_SEND_CSD:
        resp[3] = 1u << 30 | (high_speed ? 0x5a : 0x32);
        resp[2] = 0x5b5u << 20;
        resp[1] = (CARD_SECTORS / 1024 - 1) << 16;
        resp[0] = 0;
        break;
    default: break;
    }
    return true;
}

static uint8_t *data_of_card(int opcode, bool app, uint32_t arg, size_t size)
{
    static uint8_t small[64];
    memset(small, 0, sizeof small);
    if (app && opcode == SD_APP_SEND_SCR) {
        small[0] = 2;  /* knows the command below */
        small[1] = 5;  /* 1 and 4 wires */
    }
    if (!app && opcode == MMC_SWITCH) {
        small[13] = 3;  /* can do normal and high speed */
        small[16] = (arg & 0xf) == 1;
        if (arg >> 31 && small[16]) high_speed = true;
    }
    if (app || size < SECTOR) return small;
    if ((size_t)arg * SECTOR + size > (size_t)CARD_SECTORS * SECTOR) abort();
    return card_in_slot + (size_t)arg * SECTOR;
}

void pretend_command(sdmmc_hw_cmd_t cmd)
{
    if (cmd.update_clk_reg) return;
    moment();
    const int slot = (int)cmd.card_num, opcode = (int)cmd.cmd_index;
    const uint32_t arg = SDMMC.cmdarg;
    const size_t size = cmd.data_expected ? SDMMC.bytcnt.val : 0;
    static uint8_t packet[SECTOR];
    uint32_t resp[4] = { 0 };
    bool answers;
    uint8_t *there;

    if (slot == PF_C6_SLOT) {
        /* Both slots share one clock, and every switch has to put it right. */
        int khz;
        sd_host_slot_get_real_freq(ctlr->slot[slot], &khz);
        if (khz != 40000) wrong_clock++;
        answers = opcode == SD_IO_RW_DIRECT || opcode == SD_IO_RW_EXTENDED;
        there = packet;
        if (size && !cmd.rw) {
            memset(packet, (int)(wifi_fetched & 0xff), sizeof packet);
            wifi_has_data = false;
        }
    } else {
        sd_host_slot_get_real_freq(ctlr->slot[slot], &card_khz);
        if (card_khz > PF_SD_MAX_FREQ_KHZ || (card_khz > 25000 && !high_speed)) card_too_fast++;
        const bool app = app_command;
        app_command = opcode == MMC_APP_CMD;
        answers = card_answers(opcode, app, arg, resp);
        there = answers && size ? data_of_card(opcode, app, arg, size) : NULL;
        if (size && cmd.rw) card_writes++;
    }
    memcpy((void *)SDMMC.resp, resp, sizeof resp);
    if (!answers) {
        event((cmd.response_expect ? SDMMC_LL_EVENT_RTO : 0) | SDMMC_LL_EVENT_CMD_DONE);
        return;
    }
    event(SDMMC_LL_EVENT_CMD_DONE);
    if (!size) return;

    /* Pulled out halfway: the data stops and the controller's own time-out ends it. */
    const bool pulled = slot != PF_C6_SLOT && pull_at && moments >= pull_at;
    const bool whole = transfer(cmd.rw, there, size, pulled ? 1 : -1);
    if (pulled) card_in_slot = NULL;
    event(whole ? SDMMC_LL_EVENT_DATA_OVER : SDMMC_LL_EVENT_DTO | SDMMC_LL_EVENT_DATA_OVER);
}

/* ---- the Wi-Fi side ---- */

int gpio_get_level(int pin) { return pin == PF_C6_D1 ? !wifi_has_data : 1; }

static bool packet(bool send)
{
    static uint8_t data[SECTOR] __attribute__((aligned(64)));
    memset(data, 0xee, sizeof data);
    sdmmc_command_t cmd = {
        .opcode = SD_IO_RW_EXTENDED,
        .arg = (send ? 1u << 31 : 0) | SD_ARG_CMD53_BLOCK_MODE | 1,
        .flags = SCF_CMD_ADTC | SCF_RSP_R5 | (send ? 0 : SCF_CMD_READ),
        .data = data, .datalen = SECTOR, .buflen = SECTOR, .blklen = SECTOR, .timeout_ms = 1000,
    };
    const uint8_t expected = (uint8_t)(wifi_fetched & 0xff);
    esp_err_t err = sdmmc_host_do_transaction(PF_C6_SLOT, &cmd);
    return !err && !cmd.error && (send || (data[0] == expected && data[SECTOR - 1] == expected));
}

/* The Wi-Fi task sleeps until the interrupt, as ESP-Hosted does. */
static void wifi_sleep(void)
{
    while (sdmmc_host_io_int_wait(PF_C6_SLOT, 0) == ESP_OK) {
        if (!packet(false)) { wifi_errors++; break; }
        wifi_fetched++;
    }
    wifi_asleep = true;
}

static void wifi_task(void)
{
    if (!wifi_on || wifi_busy || !ctlr || !ctlr->mutex->count) return;
    wifi_busy = true;
    if (wifi_asleep && ctlr->io_intr_sem->count) {
        wifi_asleep = false;
        take(ctlr->io_intr_sem, NULL);
        if (packet(false)) wifi_fetched++;
        else wifi_errors++;
        wifi_sleep();
    }
    if (wifi_sends) {
        if (packet(true)) wifi_sent++;
        else wifi_errors++;
    }
    wifi_busy = false;
}

static void moment(void)
{
    if (no_interrupts || in_handler || wifi_busy) return;
    moments++;
    if (pull_at && moments == pull_at && (!ctlr || ctlr->mutex->count)) card_in_slot = NULL;
    if (speak_at && moments >= speak_at && (moments == speak_at || (speak_every && (moments - speak_at) % speak_every == 0))
        && wifi_on && !wifi_has_data) {
        wifi_has_data = true;
        wifi_spoken++;
        event(SDMMC_LL_EVENT_IO_SLOT1);
    }
    wifi_task();
}

bool wifi_start(void)
{
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 4;
    slot.clk = PF_C6_CLK, slot.cmd = PF_C6_CMD, slot.d0 = PF_C6_D0;
    slot.d1 = PF_C6_D1, slot.d2 = PF_C6_D2, slot.d3 = PF_C6_D3;
    /* ESP-Hosted talks to the chip first (sdmmc_card_init) and only then lets it
     * interrupt. One command stands for all of that. */
    sdmmc_command_t hello = { .opcode = SD_IO_RW_DIRECT, .flags = SCF_CMD_AC | SCF_RSP_R5, .timeout_ms = 1000 };
    if (sdmmc_host_init() || sdmmc_host_init_slot(PF_C6_SLOT, &slot)
        || sdmmc_host_set_bus_width(PF_C6_SLOT, 4) || sdmmc_host_set_card_clk(PF_C6_SLOT, 40000)
        || sdmmc_host_do_transaction(PF_C6_SLOT, &hello) || hello.error
        || sdmmc_host_io_int_enable(PF_C6_SLOT))
        return false;
    wifi_busy = true;
    wifi_sleep();
    wifi_busy = false;
    return wifi_on = true;
}

bool wifi_alive(void)
{
    speak_at = moments + 1;
    speak_every = 0;
    const long sent = wifi_sent;
    wifi_sends = true;
    for (int i = 0; i < 5; i++) moment();
    wifi_sends = false;
    speak_at = 0;
    return wifi_asleep && !wifi_has_data && wifi_fetched == wifi_spoken && wifi_sent > sent && !wifi_errors;
}

void pretend_reset(void)
{
    wifi_on = false;
    pull_at = speak_at = speak_every = 0;
    if (ctlr) sdmmc_host_deinit();
    raw = mask = dma = 0;
    memset(&SDMMC, 0, sizeof SDMMC);
    wifi_asleep = wifi_has_data = wifi_sends = app_command = false;
    card_stuck = false;
    moments = card_writes = wifi_spoken = wifi_fetched = wifi_sent = wifi_errors = wrong_clock = 0;
}

/* ---- the chip's supply for the card ---- */

esp_err_t sd_pwr_ctrl_new_on_chip_ldo(const sd_pwr_ctrl_ldo_config_t *how, sd_pwr_ctrl_handle_t *out)
{
    if (supply_on || how->ldo_chan_id != PF_SD_LDO_CHANNEL) return ESP_ERR_INVALID_ARG;
    supply_on = true;
    *out = (sd_pwr_ctrl_handle_t)&supply_on;
    return ESP_OK;
}
esp_err_t sd_pwr_ctrl_del_on_chip_ldo(sd_pwr_ctrl_handle_t h)
{
    if (!supply_on || h != (sd_pwr_ctrl_handle_t)&supply_on) abort();
    supply_on = false;
    return ESP_OK;
}
esp_err_t sd_pwr_ctrl_set_io_voltage(sd_pwr_ctrl_handle_t h, int mv)
{
    if (!supply_on || h != (sd_pwr_ctrl_handle_t)&supply_on) abort();
    if (mv != 3300) wrong_voltage++;
    return ESP_OK;
}
