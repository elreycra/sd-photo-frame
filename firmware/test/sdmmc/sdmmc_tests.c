/* Wi-Fi has to survive everything that can happen to the card, because both use
 * one controller. This is ../../main/card.c on ESP-IDF's own driver, mount code
 * and FAT code, with a pretend controller underneath. */
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../check.h"
#include "board.h"
#include "card.h"
#include "diskio_impl.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "pretend_sdmmc.h"

int check_count, check_failures;

#define SECTOR 512
#define FILE_SIZE 60000
static uint8_t *good, *blank, *before;

/* ---- the part of ESP-IDF between its mount code and FatFs ---- */

static FATFS fat;
static bool registered;
esp_err_t esp_vfs_fat_register(const esp_vfs_fat_conf_t *conf, FATFS **out)
{
    (void)conf;
    if (registered) return ESP_ERR_INVALID_STATE;
    registered = true;
    *out = &fat;
    return ESP_OK;
}
esp_err_t esp_vfs_fat_unregister_path(const char *path) { (void)path; registered = false; return ESP_OK; }
/* Only for formatting a card, which must never happen. */
static bool may_format;
/* These two do what the functions of the same name in esp_vfs_fat.c do. */
esp_err_t esp_vfs_fat_partition_drive(uint8_t drive, const esp_vfs_fat_drive_divide_arr_t parts)
{
    static uint8_t work[4096];
    if (!may_format) abort();
    return f_fdisk(drive, parts, work) == FR_OK ? ESP_OK : ESP_FAIL;
}
esp_err_t esp_vfs_fat_format_drive(uint8_t drive, const esp_vfs_fat_mount_config_t *how)
{
    static uint8_t work[4096];
    const MKFS_PARM opt = { FM_ANY, 2, 0, 0, how->allocation_unit_size };
    const char name[3] = { (char)('0' + drive), ':', 0 };
    if (!may_format || how->allocation_unit_size != 32768) abort();
    return f_mkfs(name, &opt, work, sizeof work) == FR_OK ? ESP_OK : ESP_FAIL;
}

/* ---- making a card ---- */

static DSTATUS ready(BYTE drive) { (void)drive; return 0; }
static DRESULT rd(BYTE drive, BYTE *to, DWORD at, UINT n) { (void)drive; memcpy(to, good + (size_t)at * SECTOR, (size_t)n * SECTOR); return RES_OK; }
static DRESULT wr(BYTE drive, const BYTE *from, DWORD at, UINT n) { (void)drive; memcpy(good + (size_t)at * SECTOR, from, (size_t)n * SECTOR); return RES_OK; }
static DRESULT ctl(BYTE drive, BYTE what, void *out)
{
    (void)drive;
    if (what == GET_SECTOR_COUNT) *(DWORD *)out = CARD_SECTORS;
    if (what == GET_SECTOR_SIZE) *(WORD *)out = SECTOR;
    if (what == GET_BLOCK_SIZE) *(DWORD *)out = 1;
    return RES_OK;
}

static uint8_t content(size_t at) { return (uint8_t)(at * 7 + at / 251); }

static void make_cards(void)
{
    static uint8_t work[4096], data[FILE_SIZE];
    const ff_diskio_impl_t direct = { ready, ready, rd, wr, ctl };
    const MKFS_PARM how = { .fmt = FM_FAT32 | FM_SFD, .n_fat = 2, .align = 1, .au_size = SECTOR };
    FIL f = { 0 };
    UINT n;
    good = calloc(CARD_SECTORS, SECTOR);
    blank = calloc(CARD_SECTORS, SECTOR);
    before = malloc((size_t)CARD_SECTORS * SECTOR);
    for (size_t i = 0; i < FILE_SIZE; i++) data[i] = content(i);
    ff_diskio_register(0, &direct);
    if (f_mkfs("0:", &how, work, sizeof work) || f_mount(&fat, "0:", 1) || f_open(&f, "0:/photo.jpg", FA_CREATE_NEW | FA_WRITE)
        || f_write(&f, data, sizeof data, &n) || f_close(&f) || f_mount(NULL, "0:", 0))
        abort();
    ff_diskio_unregister(0);
    memcpy(before, good, (size_t)CARD_SECTORS * SECTOR);
}

/* Reads the photo in pieces, as the decoder does. False if the card gives up. */
static bool read_photo(void)
{
    static uint8_t piece[16384];
    FIL f = { 0 };
    UINT n;
    if (f_open(&f, "0:/photo.jpg", FA_READ)) return false;
    bool ok = true, same = true;
    for (size_t at = 0; ok && at < FILE_SIZE; at += n) {
        ok = !f_read(&f, piece, sizeof piece, &n) && n;
        for (UINT i = 0; ok && i < n; i++) same &= piece[i] == content(at + i);
    }
    CHECK(same);
    f_close(&f);
    return ok;
}

/* ---- the situations, and Wi-Fi after each ---- */

typedef esp_err_t (*mount_fn)(sdmmc_card_t **);
static sdmmc_card_t *card;

static void good_card_works(mount_fn mount)
{
    card_in_slot = good;
    esp_err_t err = mount(&card);
    CHECK(err == ESP_OK);
    if (err) return;
    CHECK(read_photo());
    CHECK(wifi_alive());
    pf_card_unmount(card);
    CHECK(wifi_alive());
}

static void no_card(mount_fn mount)
{
    card_in_slot = NULL;
    for (int i = 0; i < 3; i++) {
        esp_err_t err = mount(&card);
        CHECK(err != ESP_OK && err != ESP_FAIL);  /* ESP_FAIL is for a card with something else on it */
    }
    CHECK(wifi_alive());
    good_card_works(mount);
}

static void card_without_fat(mount_fn mount)
{
    card_in_slot = blank;
    for (int i = 0; i < 2; i++) CHECK(mount(&card) == ESP_FAIL);
    CHECK(card_writes == 0);
    CHECK(wifi_alive());
    good_card_works(mount);
}

static long pulled_while_reading, pulled_while_mounting;
static void pulled_out(mount_fn mount)
{
    card_in_slot = good;
    wifi_sends = true;
    if (mount(&card) == ESP_OK) {
        for (int i = 0; i < 2; i++) if (!read_photo()) { pulled_while_reading++; break; }
        pf_card_unmount(card);
    } else {
        pulled_while_mounting++;
    }
    card_in_slot = NULL;
    pull_at = 0;
    CHECK(mount(&card) != ESP_OK);
    CHECK(wifi_alive());
    good_card_works(mount);
}

static void reading(mount_fn mount)
{
    card_in_slot = good;
    esp_err_t err = mount(&card);
    CHECK(err == ESP_OK);
    if (err) return;
    for (int i = 0; i < 3; i++) CHECK(read_photo());
    CHECK(card_khz == PF_SD_MAX_FREQ_KHZ);
    pf_card_unmount(card);
    CHECK(wifi_alive());
}

/* A restart of the frame does not help a card that hangs, only taking its power
 * away does. */
static void card_hangs(mount_fn mount)
{
    card_in_slot = good;
    esp_err_t err = mount(&card);
    CHECK(err == ESP_OK);
    if (err) return;
    const uint64_t lines = 1ull << PF_SD_CMD | 1ull << PF_SD_D0 | 1ull << PF_SD_D1 | 1ull << PF_SD_D2 | 1ull << PF_SD_D3;
    CHECK((pull_ups & lines) == 0);  /* the board has its own */
    card_stuck = true;
    CHECK(!read_photo());
    pf_card_unmount(card);
    CHECK(wifi_alive());
    good_card_works(mount);
}

/* Only pf_card_erase() may do this, and afterwards the card works. */
static void erasing(mount_fn mount)
{
    static uint8_t *copy;
    if (!copy) copy = malloc((size_t)CARD_SECTORS * SECTOR);
    uint8_t *const before_it[] = { good, blank };
    for (int i = 0; i < 2; i++) {
        memcpy(copy, before_it[i], (size_t)CARD_SECTORS * SECTOR);
        card_in_slot = copy;
        may_format = true;
        CHECK(pf_card_erase() == ESP_OK);
        may_format = false;
        CHECK(wifi_alive());
        CHECK(mount(&card) == ESP_OK);
        CHECK(!read_photo());
        pf_card_unmount(card);
    }
    card_in_slot = NULL;
    CHECK(pf_card_erase() != ESP_OK);
    CHECK(wifi_alive());
    good_card_works(mount);
}

typedef void (*situation)(mount_fn);

/* Returns how many moments it took. */
static long run(situation what, mount_fn mount, long speak, long every, long pull)
{
    pretend_reset();
    CHECK(wifi_start());
    speak_at = speak;
    speak_every = every;
    pull_at = pull;
    what(mount);
    CHECK(wifi_errors == 0);
    CHECK(wrong_clock == 0 && card_too_fast == 0 && wrong_voltage == 0);
    return moments;
}

/* What ESP-IDF's examples do: nothing special for the Wi-Fi chip. */
static esp_err_t mount_like_the_examples(sdmmc_card_t **out)
{
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    const esp_vfs_fat_mount_config_t how = { .max_files = 8 };
    host.slot = PF_SD_SLOT;
    slot.width = 4;
    slot.clk = PF_SD_CLK, slot.cmd = PF_SD_CMD, slot.d0 = PF_SD_D0;
    slot.d1 = PF_SD_D1, slot.d2 = PF_SD_D2, slot.d3 = PF_SD_D3;
    return esp_vfs_fat_sdmmc_mount(PF_CARD_MOUNT, &host, &slot, &how, out);
}

/* The tests have to notice the fault that card.c works around: on ESP-IDF
 * v6.0.3 this program crashes, as the frame would. */
static bool examples_go_wrong(void)
{
    fflush(stdout);
    pid_t child = fork();
    if (!child) {
        fclose(stderr);
        run(no_card, mount_like_the_examples, 0, 0, 0);
        _exit(check_failures != 0);
    }
    int how = 0;
    return waitpid(child, &how, 0) == child && how;
}

int main(void)
{
    make_cards();
    const struct { const char *name; situation what; } all[] = {
        { "no card", no_card },
        { "a card that does not mount", card_without_fat },
        { "a card that hangs", card_hangs },
        { "reading while Wi-Fi receives", reading },
    };
    const long steps = run(erasing, pf_card_mount, 0, 0, 0);
    for (long at = 1; at <= 60; at++) run(erasing, pf_card_mount, steps * at / 61 + 1, at % 2 ? 0 : 7, 0);

    printf("%s\n", PF_BOARD_NAME);
    for (int i = 0; i < 4; i++) {
        const long end = run(all[i].what, pf_card_mount, 0, 0, 0);
        for (long at = 1; at <= end; at++) run(all[i].what, pf_card_mount, at, 0, 0);
        for (long every = 1; every <= 40; every++) run(all[i].what, pf_card_mount, every, every, 0);
        printf("  %s: Wi-Fi spoke up at each of %ld moments\n", all[i].name, end);
    }
    /* Without Wi-Fi, as the start-up program does now, and Wi-Fi after that. */
    pretend_reset();
    card_in_slot = NULL;
    CHECK(pf_card_mount(&card) != ESP_OK);
    card_in_slot = good;
    const long ups = power_ups;
    CHECK(pf_card_mount(&card) == ESP_OK && read_photo());
    CHECK(power_ups == ups + 1);
    pf_card_unmount(card);
    CHECK(wifi_start());
    good_card_works(pf_card_mount);

    const long end = run(pulled_out, pf_card_mount, 0, 0, 0);
    for (long at = 1; at <= end; at++) run(pulled_out, pf_card_mount, 1 + at % 23, 1 + at % 11, at);
    printf("  card pulled out at each of %ld moments while Wi-Fi sent and received\n", end);
    CHECK(pulled_while_mounting > 10 && pulled_while_reading > 10);
    CHECK(!memcmp(good, before, (size_t)CARD_SECTORS * SECTOR));

    CHECK(examples_go_wrong());
    printf("%-34s %s (%d checks)\n", "card and Wi-Fi together", check_failures ? "FAILED" : "ok", check_count);
    return check_failures != 0;
}
