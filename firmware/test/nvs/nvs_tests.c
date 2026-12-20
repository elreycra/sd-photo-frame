/* Cuts the power at every write and erase while a setting is saved, with the
 * code the frame really uses: NVS from ESP-IDF and port_esp/pf_store_nvs.c, on
 * flash memory that is kept in RAM. */
#include <stdlib.h>

#include "check.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "pf_store_nvs.h"

#define SIZE 0x6000  /* as in partitions.csv */
#define SECTOR 4096
/* Enough to go through all the sectors more than twice. */
#define SAVES 700

int check_count, check_failures;

static uint8_t flash[SIZE], kept[SIZE];
static long left = -1;  /* writes until the power goes, -1 for never */
static bool dead, half;

/* How much of this write still happens. */
static size_t survives(size_t n)
{
    if (dead) return 0;
    if (left == 0) {
        dead = true;
        return half ? n / 2 : 0;
    }
    if (left > 0) left--;
    return n;
}

const esp_partition_t *esp_partition_find_first(esp_partition_type_t t, esp_partition_subtype_t s, const char *label)
{
    static const esp_partition_t nvs = { .size = SIZE, .erase_size = SECTOR, .label = "nvs" };
    return t == ESP_PARTITION_TYPE_DATA && s == ESP_PARTITION_SUBTYPE_DATA_NVS && !strcmp(label, "nvs") ? &nvs : NULL;
}

esp_err_t esp_partition_read_raw(const esp_partition_t *p, size_t from, void *to, size_t n)
{
    if (dead) return ESP_FAIL;
    if (from + n > p->size) return ESP_ERR_INVALID_SIZE;
    memcpy(to, flash + from, n);
    return ESP_OK;
}

esp_err_t esp_partition_write_raw(const esp_partition_t *p, size_t to, const void *from, size_t n)
{
    if (to + n > p->size) return ESP_ERR_INVALID_SIZE;
    size_t done = survives(n);
    /* Flash can only turn ones into zeros. */
    for (size_t i = 0; i < done; i++) flash[to + i] &= ((const uint8_t *)from)[i];
    return dead ? ESP_FAIL : ESP_OK;
}

esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t from, size_t n)
{
    if (from + n > p->size || from % SECTOR || n % SECTOR) return ESP_ERR_INVALID_SIZE;
    memset(flash + from, 0xFF, survives(n));
    return dead ? ESP_FAIL : ESP_OK;
}

esp_err_t esp_partition_read(const esp_partition_t *p, size_t from, void *to, size_t n) { return esp_partition_read_raw(p, from, to, n); }
esp_err_t esp_partition_write(const esp_partition_t *p, size_t to, const void *from, size_t n) { return esp_partition_write_raw(p, to, from, n); }
const char *esp_err_to_name(esp_err_t e) { (void)e; return "error"; }

static pf_store store;
static pf_nvs state;

static pf_err power_on(long writes)
{
    dead = false;
    left = -1;
    nvs_flash_deinit();
    left = writes;
    return pf_store_nvs_open(&store, &state);
}

#define PASSWORD "a Wi-Fi password, which must never get lost with a setting"

static const char *scenario(pf_hangs before, pf_hangs after, long cut, long cut_again, bool *hit, bool *hit_again)
{
    pf_hangs h;
    char text[100];
    if (power_on(-1)) return "cannot open";
    left = cut;
    bool told = pf_settings_save_hangs(&store, after) == PF_OK;
    *hit = dead;
    if (!*hit && !told) return "cannot save";
    /* Opening tidies up, and can lose power as well. */
    power_on(cut_again);
    *hit_again = dead;

    if (power_on(-1)) return "cannot open after the cut";
    if (pf_settings_load_hangs(&store, &h)) return "the setting is gone";
    if (h != after && (told || h != before)) return "the setting is wrong";
    if (store.get(store.ctx, "wifi", text, sizeof text) || strcmp(text, PASSWORD)) return "the password is gone";
    if (pf_settings_save_hangs(&store, before) || power_on(-1) || pf_settings_load_hangs(&store, &h) || h != before)
        return "cannot save any more";
    return NULL;
}

int main(void)
{
    pf_hangs h = PF_PORTRAIT;
    long tried = 0;
    memset(flash, 0xFF, sizeof flash);
    CHECK_ERR(power_on(-1), PF_OK);
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_ERR_NOT_FOUND);
    CHECK(h == PF_LANDSCAPE);
    CHECK_ERR(store.set(store.ctx, "wifi", PASSWORD), PF_OK);
    CHECK_ERR(pf_settings_save_hangs(&store, h), PF_OK);
    /* A text too long for the caller is an error, not a cut off text. */
    char small[8];
    CHECK_ERR(store.get(store.ctx, "wifi", small, sizeof small), PF_ERR_BAD_FORMAT);

    for (int save = 0; save < SAVES && check_failures < 5; save++) {
        pf_hangs other = h == PF_PORTRAIT ? PF_LANDSCAPE : PF_PORTRAIT;
        memcpy(kept, flash, sizeof flash);
        for (int k = 0; k < 2; k++) {
            half = k;
            bool hit = true, hit_again;
            for (long cut = 0; hit; cut++) {
                hit_again = true;
                for (long again = 0; hit_again; again++) {
                    memcpy(flash, kept, sizeof flash);
                    const char *wrong = scenario(h, other, cut, again, &hit, &hit_again);
                    check_count++;
                    tried++;
                    if (!wrong) continue;
                    check_failures++;
                    fprintf(stderr, "FAILED save %d, power cut at write %ld and %ld, %s: %s\n", save, cut, again,
                            half ? "half written" : "nothing written", wrong);
                    if (check_failures >= 5) goto done;
                }
            }
        }
        memcpy(flash, kept, sizeof flash);
        CHECK_ERR(power_on(-1), PF_OK);
        CHECK_ERR(pf_settings_save_hangs(&store, other), PF_OK);
        h = other;
    }
done:
    /* Rubbish in the flash: NVS starts over, like on a new frame. */
    nvs_flash_deinit();
    for (int i = 0; i < SIZE; i++) flash[i] = (uint8_t)(i * 31 >> 3);
    CHECK_ERR(power_on(-1), PF_OK);
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_ERR_NOT_FOUND);
    CHECK(h == PF_LANDSCAPE);
    CHECK_ERR(pf_settings_save_hangs(&store, PF_PORTRAIT), PF_OK);

    /* The flash does not answer: the frame goes on with landscape. */
    nvs_flash_deinit();
    dead = true;
    h = PF_PORTRAIT;
    CHECK_ERR(pf_store_nvs_open(&store, &state), PF_ERR_IO);
    CHECK_ERR(pf_settings_load_hangs(&store, &h), PF_ERR_IO);
    CHECK(h == PF_LANDSCAPE);
    CHECK_ERR(pf_settings_save_hangs(&store, PF_PORTRAIT), PF_ERR_IO);

    printf("  %ld power cuts during %d saves\n", tried, SAVES);
    printf("%-34s %s (%d checks)\n", "settings, the chip's own storage", check_failures ? "FAILED" : "ok", check_count);
    return check_failures != 0;
}
