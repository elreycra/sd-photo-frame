/* Builds with ESP-IDF v6.0.3. NOT RUN ON A BOARD YET.
 *
 * Three things hang on the screen's ribbon cable: the panel itself (picture over
 * DSI), a small chip that switches the power and the light, and the GT911 touch
 * chip. The last two share one I2C bus. The red and black cable only brings the
 * power. Numbers and sources are in the board file. */
#include "screen.h"

#include "board.h"
#include "driver/i2c_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "screen_table.h"

static const char *TAG = "screen";

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t control, touch;
static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t frame_done;

/* ---- power and light ---- */

static esp_err_t set(uint8_t reg, uint8_t value)
{
    const uint8_t data[2] = { reg, value };
    return i2c_master_transmit(control, data, sizeof data, 100);
}

/* The order and the times are those of Waveshare's own code [J]. */
static esp_err_t power_on(void)
{
    const i2c_master_bus_config_t config = {
        .i2c_port = -1, .sda_io_num = PF_I2C_SDA, .scl_io_num = PF_I2C_SCL, .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true,
    };
    const i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = PF_LCD_CONTROL_ADDRESS, .scl_speed_hz = 100000,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&config, &bus), TAG, "I2C");
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &device, &control), TAG, "I2C");
    ESP_RETURN_ON_ERROR(set(PF_LCD_CONTROL_POWER, 0x11), TAG, "the screen does not answer. Check the ribbon cable and the red and black power cable");
    ESP_RETURN_ON_ERROR(set(PF_LCD_CONTROL_POWER, 0x17), TAG, "power");
    ESP_RETURN_ON_ERROR(set(PF_LCD_CONTROL_BRIGHTNESS, 0), TAG, "light");
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_RETURN_ON_ERROR(set(PF_LCD_CONTROL_BRIGHTNESS, 255), TAG, "light");
    vTaskDelay(pdMS_TO_TICKS(1000));
    return set(PF_LCD_CONTROL_BRIGHTNESS, 0);
}

void pf_screen_light(int percent)
{
    /* Eyes notice small steps in the dark much more than in bright light. */
    int value = percent <= 0 ? 0 : percent >= 100 ? 255 : 4 + 251 * percent * percent / 10000;
    if (control && set(PF_LCD_CONTROL_BRIGHTNESS, (uint8_t)value) != ESP_OK) ESP_LOGW(TAG, "the light does not answer");
}

/* ---- picture ---- */

static IRAM_ATTR bool on_frame_done(esp_lcd_panel_handle_t p, esp_lcd_dpi_panel_event_data_t *e, void *ctx)
{
    (void)p; (void)e; (void)ctx;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(frame_done, &wake);
    return wake == pdTRUE;
}

static esp_err_t start_panel(void)
{
    const esp_ldo_channel_config_t supply = { .chan_id = PF_LCD_DSI_LDO_CHANNEL, .voltage_mv = PF_LCD_DSI_LDO_MV };
    const esp_lcd_dsi_bus_config_t dsi = {
        .bus_id = 0, .num_data_lanes = PF_LCD_DSI_LANES, .lane_bit_rate_mbps = PF_LCD_DSI_LANE_MBPS,
    };
    const esp_lcd_dbi_io_config_t commands = { .virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8 };
    const esp_lcd_dpi_panel_config_t dpi = {
        .virtual_channel = 0, .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT, .dpi_clock_freq_mhz = PF_LCD_DPI_CLOCK_MHZ,
        .in_color_format = LCD_COLOR_FMT_RGB565, .out_color_format = LCD_COLOR_FMT_RGB565, .num_fbs = 3,
        .video_timing = {
            .h_size = PF_LCD_NATIVE_WIDTH, .v_size = PF_LCD_NATIVE_HEIGHT,
            .hsync_pulse_width = PF_LCD_HSYNC_PULSE, .hsync_back_porch = PF_LCD_HSYNC_BACK_PORCH,
            .hsync_front_porch = PF_LCD_HSYNC_FRONT_PORCH, .vsync_pulse_width = PF_LCD_VSYNC_PULSE,
            .vsync_back_porch = PF_LCD_VSYNC_BACK_PORCH, .vsync_front_porch = PF_LCD_VSYNC_FRONT_PORCH,
        },
    };
    static esp_ldo_channel_handle_t ldo;
    esp_lcd_dsi_bus_handle_t dsi_bus;
    esp_lcd_panel_io_handle_t io;
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&supply, &ldo), TAG, "supply");
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&dsi, &dsi_bus), TAG, "DSI");
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi_bus, &commands, &io), TAG, "DSI commands");
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_dpi(dsi_bus, &dpi, &panel), TAG, "DSI picture");

#define SEND(reg, ...) ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, reg, (const uint8_t[]){ __VA_ARGS__ }, sizeof((const uint8_t[]){ __VA_ARGS__ })), TAG, "panel")
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x01, NULL, 0), TAG, "panel reset");
    vTaskDelay(pdMS_TO_TICKS(120));
    uint8_t id[3] = { 0 };
    esp_err_t heard = esp_lcd_panel_io_rx_param(io, 0x04, id, sizeof id);
    ESP_LOGI(TAG, "panel says %02x %02x %02x (%s)", id[0], id[1], id[2], esp_err_to_name(heard));
    SEND(0xE0, 0x00);
    SEND(0x36, 0x00);  /* not mirrored */
    SEND(0x3A, 0x55);  /* 16 bits for each pixel */
    SEND(0x80, PF_LCD_DSI_LANES - 1);
    for (size_t i = 0; i < pf_panel_start_count; i++) {
        SEND(pf_panel_start[i].reg, pf_panel_start[i].value);
        if (pf_panel_start[i].wait_ms) vTaskDelay(pdMS_TO_TICKS(pf_panel_start[i].wait_ms));
    }
#undef SEND
    const esp_lcd_dpi_panel_event_callbacks_t events = { .on_frame_buf_complete = on_frame_done };
    ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_register_event_callbacks(panel, &events, NULL), TAG, "events");
    return esp_lcd_panel_init(panel);
}

esp_err_t pf_screen_start(uint16_t *pictures[3])
{
    /* Counts up to 2, see below. */
    frame_done = xSemaphoreCreateCounting(2, 0);
    if (!frame_done) return ESP_ERR_NO_MEM;
    ESP_RETURN_ON_ERROR(power_on(), TAG, "power");
    ESP_RETURN_ON_ERROR(start_panel(), TAG, "panel");
    return esp_lcd_dpi_panel_get_frame_buffer(panel, 3, (void **)&pictures[0], (void **)&pictures[1], (void **)&pictures[2]);
}

void pf_screen_show(const uint16_t *picture)
{
    /* For a picture that the driver owns this copies nothing. It writes the
     * cache to memory and takes the picture for the next frame. */
    esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, 0, PF_LCD_NATIVE_WIDTH, PF_LCD_NATIVE_HEIGHT, picture);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "show: %s", esp_err_to_name(err));
        return;
    }
    /* The frame that is on its way may still be the old picture, and the one
     * after it can have been prepared already. After two it is free. */
    while (xSemaphoreTake(frame_done, 0) == pdTRUE) {}
    for (int i = 0; i < 2; i++)
        if (xSemaphoreTake(frame_done, pdMS_TO_TICKS(200)) != pdTRUE) {
            ESP_LOGE(TAG, "the screen has stopped");
            return;
        }
}

/* ---- touch ---- */

#define TOUCH_STATUS 0x814E

static esp_err_t read_touch(uint16_t reg, uint8_t *out, size_t n)
{
    const uint8_t at[2] = { (uint8_t)(reg >> 8), (uint8_t)reg };
    return i2c_master_transmit_receive(touch, at, sizeof at, out, n, 50);
}

/* The address depends on a wire that the chip looks at when it starts. */
static bool find_touch(void)
{
    static const uint8_t addresses[] = { 0x5D, 0x14 };
    for (size_t i = 0; i < sizeof addresses; i++) {
        if (i2c_master_probe(bus, addresses[i], 50) != ESP_OK) continue;
        const i2c_device_config_t device = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addresses[i], .scl_speed_hz = 400000,
        };
        if (i2c_master_bus_add_device(bus, &device, &touch) != ESP_OK) return false;
        char name[5] = "";
        read_touch(0x8140, (uint8_t *)name, 4);
        ESP_LOGI(TAG, "touch chip GT%.4s at 0x%02x", name, addresses[i]);
        return true;
    }
    return false;
}

bool pf_screen_touch(uint16_t *x, uint16_t *y)
{
    static bool down;
    static uint16_t last_x, last_y;
    static TickType_t tried;
    if (!bus) return false;
    if (!touch) {
        /* It can need a moment after the power came on. */
        if (tried && xTaskGetTickCount() - tried < pdMS_TO_TICKS(1000)) return false;
        bool first = !tried;
        tried = xTaskGetTickCount() | 1;
        if (!find_touch()) {
            if (first) ESP_LOGW(TAG, "the touch chip does not answer yet");
            return false;
        }
    }
    uint8_t s, p[8];
    /* Bit 7 says that there is something new, the last four bits how many fingers. */
    if (read_touch(TOUCH_STATUS, &s, 1) == ESP_OK && s & 0x80) {
        int fingers = s & 15;
        down = fingers > 0 && fingers <= 5 && read_touch(TOUCH_STATUS + 1, p, sizeof p) == ESP_OK;
        if (down) {
            last_x = (uint16_t)(p[1] | p[2] << 8);
            last_y = (uint16_t)(p[3] | p[4] << 8);
        }
        const uint8_t seen[3] = { TOUCH_STATUS >> 8, TOUCH_STATUS & 255, 0 };
        i2c_master_transmit(touch, seen, sizeof seen, 50);
    }
    *x = last_x;
    *y = last_y;
    return down;
}
