/*
 * Copyright 2026 oemaix
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "portula_panel.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "portula_font.h"
#include "portula_logic.h"
#include "sdkconfig.h"

static const char *TAG = "portula-panel";

#define PANEL_W PORTULA_PANEL_W
#define PANEL_H PORTULA_PANEL_H
#define SCRATCH_BYTES PORTULA_SCRATCH_BYTES

/* The one scratch buffer. The panel task is the only caller (P-0018). */
static uint8_t s_scratch[SCRATCH_BYTES];
static esp_lcd_panel_io_handle_t s_io;
static SemaphoreHandle_t s_color_done;
static bool s_up;
static int s_bl = -1;
/* Audio Kit GPIO21 is a level. The Core backlight is a PWM (P-0093). */
static bool s_bl_level;

static bool IRAM_ATTR color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *edata, void *ctx)
{
    (void)io;
    (void)edata;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &wake);
    return wake == pdTRUE;
}

static void color_wait(void)
{
    xSemaphoreTake(s_color_done, portMAX_DELAY);
}

static bool pin_ok(int pin)
{
    return portula_gpio_ok(pin);
}

static uint16_t swap16(uint16_t color)
{
    return portula_swap16(color);
}

static void cmd(uint8_t command, const uint8_t *data, size_t len)
{
    esp_lcd_panel_io_tx_param(s_io, command, data, len);
}

static void panel_hw_init(bool software_reset)
{
    static const uint8_t gamma_p[] = {
        0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    };
    static const uint8_t gamma_n[] = {
        0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    };
#if defined(CONFIG_PORTULA_BOARD_A1S)
    /* ILI9341 memory is 240x320. MV makes the window 320x240. MY and MX stay clear (P-0092). */
    const uint8_t madctl = 0x28;
#else
    /* 2018.03 TN, buttons along the bottom. 0x68 swaps axes and puts the top row on the right (P-0054). */
    const uint8_t madctl = 0x08;
#endif

    if (software_reset) {
        cmd(0x01, NULL, 0);
        vTaskDelay(pdMS_TO_TICKS(120));
    }

    cmd(0xCF, (const uint8_t[]){0x00, 0xC1, 0x30}, 3);
    cmd(0xED, (const uint8_t[]){0x64, 0x03, 0x12, 0x81}, 4);
    cmd(0xE8, (const uint8_t[]){0x85, 0x00, 0x78}, 3);
    cmd(0xCB, (const uint8_t[]){0x39, 0x2C, 0x00, 0x34, 0x02}, 5);
    cmd(0xF7, (const uint8_t[]){0x20}, 1);
    cmd(0xEA, (const uint8_t[]){0x00, 0x00}, 2);
    cmd(0xC0, (const uint8_t[]){0x23}, 1);
    cmd(0xC1, (const uint8_t[]){0x10}, 1);
    cmd(0xC5, (const uint8_t[]){0x3E, 0x28}, 2);
    cmd(0xC7, (const uint8_t[]){0x86}, 1);
    cmd(0x36, &madctl, 1);
    cmd(0x3A, (const uint8_t[]){0x55}, 1);
    cmd(0xB1, (const uint8_t[]){0x00, 0x18}, 2);
    cmd(0xB6, (const uint8_t[]){0x08, 0x82, 0x27}, 3);
    cmd(0xF2, (const uint8_t[]){0x00}, 1);
    cmd(0x26, (const uint8_t[]){0x01}, 1);
    cmd(0xE0, gamma_p, sizeof(gamma_p));
    cmd(0xE1, gamma_n, sizeof(gamma_n));
    cmd(0x11, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x29, NULL, 0);
    /* Inversion off. The 2019.7 IPS correction is inversion on, and it does not belong on the Core TN (P-0054). */
    cmd(0x20, NULL, 0);
}

static void backlight_open(void)
{
    s_bl = CONFIG_PORTULA_GPIO_LCD_BL;
    s_bl_level = false;
    if (!pin_ok(s_bl)) {
        s_bl = -1;
        return;
    }
#if defined(CONFIG_PORTULA_BOARD_A1S)
    /* GPIO21 is BL and both NS4150C CTRL pins. A PWM would chop shutdown (P-0093). */
    gpio_config_t level = {
        .pin_bit_mask = 1ULL << s_bl,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    if (gpio_config(&level) != ESP_OK) {
        s_bl = -1;
        return;
    }
    s_bl_level = true;
    gpio_set_level((gpio_num_t)s_bl, 1);
    return;
#else
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_channel_config_t channel = {
        .gpio_num = s_bl,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 255,
        .hpoint = 0,
    };
    if (ledc_timer_config(&timer) != ESP_OK || ledc_channel_config(&channel) != ESP_OK) {
        s_bl = -1;
    }
#endif
}

bool portula_panel_open(void)
{
    int mosi = CONFIG_PORTULA_GPIO_LCD_MOSI;
    int miso = CONFIG_PORTULA_GPIO_LCD_MISO;
    int clk = CONFIG_PORTULA_GPIO_LCD_CLK;
    int cs = CONFIG_PORTULA_GPIO_LCD_CS;
    int dc = CONFIG_PORTULA_GPIO_LCD_DC;
    int rst = CONFIG_PORTULA_GPIO_LCD_RST;
    if (!pin_ok(mosi) || !pin_ok(clk) || !pin_ok(cs) || !pin_ok(dc)) {
        ESP_LOGI(TAG, "panel pins unset");
        return false;
    }

    if (pin_ok(rst)) {
        gpio_config_t io = {
            .pin_bit_mask = 1ULL << rst,
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io);
        gpio_set_level((gpio_num_t)rst, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
        gpio_set_level((gpio_num_t)rst, 1);
        vTaskDelay(pdMS_TO_TICKS(120));
    }

    spi_bus_config_t bus = {
        .mosi_io_num = mosi,
        .miso_io_num = pin_ok(miso) ? miso : -1,
        .sclk_io_num = clk,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SCRATCH_BYTES,
    };
    s_color_done = xSemaphoreCreateBinary();
    if (s_color_done == NULL) {
        ESP_LOGE(TAG, "panel semaphore failed");
        return false;
    }
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = cs,
        .dc_gpio_num = dc,
        .spi_mode = 0,
        /* 40 MHz is the write clock this panel uses. 20 MHz made a repaint slow enough to watch (P-0061). */
        .pclk_hz = 40 * 1000 * 1000,
        .trans_queue_depth = 8,
        .on_color_trans_done = color_done,
        .user_ctx = s_color_done,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    if (spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK ||
        esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &io_cfg, &s_io) != ESP_OK) {
        ESP_LOGE(TAG, "panel spi failed");
        return false;
    }
    panel_hw_init(!pin_ok(rst));
    backlight_open();
    s_up = true;
#if defined(CONFIG_PORTULA_BOARD_A1S)
    ESP_LOGI(TAG, "ili9341 320x240 madctl 0x28");
#else
    ESP_LOGI(TAG, "tn panel 320x240");
#endif
    return true;
}

void portula_panel_backlight(bool full)
{
    if (s_bl < 0) {
        return;
    }
    if (s_bl_level) {
        /* Low is backlight off and both amplifiers shut down (P-0093). */
        gpio_set_level((gpio_num_t)s_bl, full ? 1 : 0);
        return;
    }
    /* Dim is a low duty, not a measured current (D-0022). */
    uint32_t duty = portula_backlight_duty(full);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static bool clip_rect(int *x, int *y, int *w, int *h)
{
    return portula_clip_rect(x, y, w, h);
}

void portula_panel_fill(int x, int y, int w, int h, uint16_t color)
{
    if (!s_up || !clip_rect(&x, &y, &w, &h)) {
        return;
    }
    uint16_t swapped = swap16(color);
    int line_bytes = w * 2;
    int rows = portula_scratch_rows(w);
    if (rows < 1) {
        return;
    }
    for (int i = 0; i < line_bytes / 2; i++) {
        ((uint16_t *)s_scratch)[i] = swapped;
    }
    int done = 0;
    while (done < h) {
        int n = h - done;
        if (n > rows) {
            n = rows;
        }
        for (int row = 1; row < n; row++) {
            memcpy(s_scratch + (size_t)row * line_bytes, s_scratch, (size_t)line_bytes);
        }
        uint8_t caset[4] = {
            (uint8_t)(x >> 8), (uint8_t)x,
            (uint8_t)((x + w - 1) >> 8), (uint8_t)(x + w - 1),
        };
        uint8_t raset[4] = {
            (uint8_t)((y + done) >> 8), (uint8_t)(y + done),
            (uint8_t)((y + done + n - 1) >> 8), (uint8_t)(y + done + n - 1),
        };
        esp_lcd_panel_io_tx_param(s_io, 0x2A, caset, 4);
        esp_lcd_panel_io_tx_param(s_io, 0x2B, raset, 4);
        if (esp_lcd_panel_io_tx_color(s_io, 0x2C, s_scratch, (size_t)line_bytes * n) == ESP_OK) {
            /* The driver queues the pixels and returns. The next row reuses this buffer (P-0060). */
            color_wait();
        }
        done += n;
    }
}

void portula_panel_text(int x, int y, int max_w, const char *text, uint16_t fg, uint16_t bg)
{
    if (!s_up || text == NULL || max_w <= 0) {
        return;
    }
    int chars = 0;
    while (text[chars] != '\0' && (chars + 1) * 8 <= max_w && chars < 40) {
        chars++;
    }
    if (chars == 0) {
        return;
    }
    int w = chars * 8;
    int h = 8;
    int draw_x = x;
    int draw_y = y;
    if (!clip_rect(&draw_x, &draw_y, &w, &h) || w != chars * 8 || h != 8) {
        return;
    }
    uint16_t fg_s = swap16(fg);
    uint16_t bg_s = swap16(bg);
    uint16_t *pix = (uint16_t *)s_scratch;
    for (int row = 0; row < 8; row++) {
        for (int i = 0; i < chars; i++) {
            uint8_t bits = portula_font_glyph(text[i])[row];
            for (int col = 0; col < 8; col++) {
                pix[row * w + i * 8 + col] = (bits & (1u << col)) ? fg_s : bg_s;
            }
        }
    }
    uint8_t caset[4] = {
        (uint8_t)(draw_x >> 8), (uint8_t)draw_x,
        (uint8_t)((draw_x + w - 1) >> 8), (uint8_t)(draw_x + w - 1),
    };
    uint8_t raset[4] = {
        (uint8_t)(draw_y >> 8), (uint8_t)draw_y,
        (uint8_t)((draw_y + h - 1) >> 8), (uint8_t)(draw_y + h - 1),
    };
    esp_lcd_panel_io_tx_param(s_io, 0x2A, caset, 4);
    esp_lcd_panel_io_tx_param(s_io, 0x2B, raset, 4);
    if (esp_lcd_panel_io_tx_color(s_io, 0x2C, s_scratch, (size_t)w * h * 2) == ESP_OK) {
        color_wait();
    }
}
