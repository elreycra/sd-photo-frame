/* Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET.
 *
 * The main chip has no radio. Wi-Fi comes from the ESP32-C6 next to it, and
 * esp_hosted and esp_wifi_remote make it look like a built-in one. They start
 * before app_main(), and so before the card, as card.c needs it. */
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "mdns.h"
#include "net.h"
#include "pf_time.h"

static const char *TAG = "net";

#define GOT_ADDRESS BIT0
#define LOST BIT1
#define JOIN_MS 30000
#define YEAR_2025 1735689600

static EventGroupHandle_t events;
static atomic_bool online;
static atomic_int lost_why;
static atomic_bool wanted;  /* to be connected, so a loss is news */

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        atomic_store(&online, true);
        xEventGroupSetBits(events, GOT_ADDRESS);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *e = data;
        atomic_store(&online, false);
        atomic_store(&lost_why, e->reason);
        if (atomic_load(&wanted)) ESP_LOGI(TAG, "no Wi-Fi, reason %d", e->reason);
        xEventGroupSetBits(events, LOST);
    }
}

esp_err_t pf_net_start(void)
{
    events = xEventGroupCreate();
    if (!events) return ESP_ERR_NO_MEM;
    esp_err_t err = esp_netif_init();
    if (err == ESP_OK) err = esp_event_loop_create_default();
    if (err != ESP_OK) return err;
    if (!esp_netif_create_default_wifi_sta()) return ESP_ERR_NO_MEM;
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    sntp.start = false;  /* after the first address */
    return esp_netif_sntp_init(&sntp);
}

/* Asked again each time, because the Wi-Fi chip may need a moment. */
static bool radio_on(void)
{
    static bool ready;
    if (ready) return true;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_wifi_init(&config);
    /* The password is in our own storage. Not a second time on the other chip. */
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the Wi-Fi chip does not start: %s", esp_err_to_name(err));
        return false;
    }
    /* Photos should arrive fast, and the frame hangs on a plug. */
    esp_wifi_set_ps(WIFI_PS_NONE);
    return ready = true;
}

int pf_net_scan(pf_network *out, int max)
{
    if (!radio_on() || esp_wifi_scan_start(NULL, true) != ESP_OK) return -1;
    uint16_t n = 0;
    if (esp_wifi_scan_get_ap_num(&n) != ESP_OK) return -1;
    if (n > 60) n = 60;
    wifi_ap_record_t *found = calloc(n ? n : 1, sizeof *found);
    if (!found || esp_wifi_scan_get_ap_records(&n, found) != ESP_OK) {
        free(found);
        esp_wifi_clear_ap_list();
        return -1;
    }
    int count = 0;
    /* Strongest first. A house with several senders has one name several times. */
    for (int i = 0; i < n && count < max; i++) {
        const char *name = (const char *)found[i].ssid;
        bool known = !name[0];
        for (int k = 0; k < count && !known; k++) known = !strcmp(out[k].name, name);
        if (known) continue;
        out[count] = (pf_network){ .rssi = found[i].rssi,
                                   .locked = found[i].authmode != WIFI_AUTH_OPEN && found[i].authmode != WIFI_AUTH_OWE };
        strlcpy(out[count++].name, name, sizeof out->name);
    }
    free(found);
    return count;
}

/* What the router or the chip says when the password is wrong. A weak signal can
 * look the same once, so it has to happen twice. */
static bool is_password_trouble(int why)
{
    return why == WIFI_REASON_AUTH_FAIL || why == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || why == WIFI_REASON_HANDSHAKE_TIMEOUT ||
           why == WIFI_REASON_MIC_FAILURE || why == WIFI_REASON_AUTH_EXPIRE || why == WIFI_REASON_802_1X_AUTH_FAILED;
}

pf_wifi_result pf_net_join(const char *name, const char *password, const atomic_bool *stop)
{
    if (!radio_on()) return PF_WIFI_BROKEN;
    wifi_config_t config = { .sta = { .pmf_cfg = { .capable = true }, .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
                                      .scan_method = WIFI_ALL_CHANNEL_SCAN, .sort_method = WIFI_CONNECT_AP_BY_SIGNAL } };
    /* A name of 32 bytes or a key of 64 fills its field, without a 0 at the end. */
    memcpy(config.sta.ssid, name, strnlen(name, sizeof config.sta.ssid));
    memcpy(config.sta.password, password, strnlen(password, sizeof config.sta.password));
    config.sta.threshold.authmode = password[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    atomic_store(&wanted, false);
    esp_wifi_disconnect();
    pf_sleep_ms(200);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    memset(&config, 0, sizeof config);
    if (err != ESP_OK) return err == ESP_ERR_WIFI_PASSWORD ? PF_WIFI_WRONG_PASSWORD : PF_WIFI_BROKEN;

    uint32_t start = pf_ms();
    int refused = 0;
    bool joined = false;
    atomic_store(&wanted, true);
    while (!joined && refused < 2 && pf_ms() - start < JOIN_MS && !atomic_load(stop)) {
        xEventGroupClearBits(events, GOT_ADDRESS | LOST);
        if (esp_wifi_connect() != ESP_OK) {
            pf_sleep_ms(1000);
            continue;
        }
        EventBits_t got = 0;
        while (!got && pf_ms() - start < JOIN_MS && !atomic_load(stop))
            got = xEventGroupWaitBits(events, GOT_ADDRESS | LOST, pdFALSE, pdFALSE, pdMS_TO_TICKS(200));
        if (got & GOT_ADDRESS) joined = true;
        else if (got & LOST) {
            if (is_password_trouble(atomic_load(&lost_why))) refused++;
            pf_sleep_ms(500);
        }
    }
    if (joined) {
        static bool asked;
        if (!asked) esp_netif_sntp_start();
        asked = true;
        return PF_WIFI_JOINED;
    }
    atomic_store(&wanted, false);
    esp_wifi_disconnect();
    return refused >= 2 ? PF_WIFI_WRONG_PASSWORD : PF_WIFI_NO_ANSWER;
}

bool pf_net_status(int *rssi)
{
    wifi_ap_record_t ap;
    *rssi = 0;
    if (!atomic_load(&online)) return false;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) *rssi = ap.rssi;
    return true;
}

void pf_net_announce(const char *id, const char *name, char host[33])
{
    static bool running;
    if (!running) {
        if (mdns_init() != ESP_OK) return;
        running = true;
        mdns_hostname_set("photoframe");
        mdns_txt_item_t txt[] = { { "id", id }, { "name", name }, { "api", "1" } };
        mdns_service_add(name, "_photoframe", "_tcp", 80, txt, sizeof txt / sizeof *txt);
    } else {
        mdns_instance_name_set(name);
        mdns_service_instance_name_set("_photoframe", "_tcp", name);
        mdns_service_txt_item_set("_photoframe", "_tcp", "name", name);
    }
    /* With two frames in one house, the second one is told to become
     * photoframe-2. The code on the screen has to say so too. */
    pf_sleep_ms(2000);
    char now[MDNS_NAME_BUF_LEN];
    if (mdns_hostname_get(now) == ESP_OK && strlen(now) <= 30) strlcpy(host, now, 33);
}

int64_t pf_net_time(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec > YEAR_2025 ? (int64_t)now.tv_sec : 0;
}

void pf_net_web(pf_web_call *c)
{
    char auth[240];
    c->status = 0;
    c->got = 0;
    snprintf(auth, sizeof auth, "Bearer %s", c->token);
    const esp_http_client_config_t config = {
        .url = c->url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = c->timeout_ms,
        .user_agent = c->agent, .disable_auto_redirect = true, .buffer_size = 4096, .buffer_size_tx = 1024,
    };
    esp_http_client_handle_t h = esp_http_client_init(&config);
    if (!h) return;
    static const struct { const char *name; esp_http_client_method_t method; } methods[] = {
        { "GET", HTTP_METHOD_GET }, { "PUT", HTTP_METHOD_PUT }, { "DELETE", HTTP_METHOD_DELETE },
    };
    for (size_t i = 0; i < sizeof methods / sizeof *methods; i++)
        if (!strcmp(methods[i].name, c->method)) esp_http_client_set_method(h, methods[i].method);
    int body = c->json ? (int)strlen(c->json) : 0;
    esp_http_client_set_header(h, "Authorization", auth);
    if (body) esp_http_client_set_header(h, "Content-Type", "application/json");
    esp_err_t err = esp_http_client_open(h, body);
    if (err == ESP_OK && (!body || esp_http_client_write(h, c->json, body) == body) && esp_http_client_fetch_headers(h) >= 0) {
        bool whole = true;
        while (c->got < c->cap) {
            int n = esp_http_client_read(h, (char *)c->out + c->got, (int)(c->cap - c->got));
            if (n < 0 || (c->stop && atomic_load(c->stop))) whole = false;
            if (!whole) break;
            if (n <= 0) break;
            c->got += (size_t)n;
        }
        if (whole) c->status = esp_http_client_get_status_code(h);
    } else if (err != ESP_OK) {
        ESP_LOGW(TAG, "the mailbox does not answer: %s", esp_err_to_name(err));
    }
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    memset(auth, 0, sizeof auth);
}
