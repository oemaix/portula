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

#include "portula_codec.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "portula_logic.h"
#include "sdkconfig.h"

static const char *TAG = "portula-codec";

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_codec;
static i2s_chan_handle_t s_rx;
static bool s_ready;
static bool s_muted;
static uint8_t s_gain;
static uint32_t s_hz;

static bool pin_ok(int pin)
{
    return pin >= 0 && pin <= 39;
}

static esp_err_t reg_write(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(s_codec, buf, sizeof(buf), 50);
}

static void scan_bus(void)
{
    ESP_LOGI(TAG, "i2c scan");
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(s_bus, addr, 20) == ESP_OK) {
            ESP_LOGI(TAG, "i2c ack 0x%02x", addr);
        }
    }
}

static void hold_dout_idle(void)
{
    int dout = CONFIG_PORTULA_GPIO_I2S_DOUT;
    if (!pin_ok(dout)) {
        return;
    }
    /* Phase 1 does not clock the SK6812 on this net (P-0051). */
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << dout,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);
}

static bool pins_ready(void)
{
    return pin_ok(CONFIG_PORTULA_GPIO_I2C_SDA) && pin_ok(CONFIG_PORTULA_GPIO_I2C_SCL) &&
           pin_ok(CONFIG_PORTULA_GPIO_I2S_MCLK) && pin_ok(CONFIG_PORTULA_GPIO_I2S_BCLK) &&
           pin_ok(CONFIG_PORTULA_GPIO_I2S_WS) && pin_ok(CONFIG_PORTULA_GPIO_I2S_DIN) &&
           CONFIG_PORTULA_I2C_CODEC_ADDR != 0;
}

static bool i2s_open(uint32_t sample_hz)
{
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 6;
    chan.dma_frame_num = 128;
    if (i2s_new_channel(&chan, NULL, &s_rx) != ESP_OK) {
        s_rx = NULL;
        return false;
    }

    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_hz),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_MCLK,
            .bclk = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_BCLK,
            .ws = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    if (i2s_channel_init_std_mode(s_rx, &std) != ESP_OK || i2s_channel_enable(s_rx) != ESP_OK) {
        i2s_del_channel(s_rx);
        s_rx = NULL;
        return false;
    }
    s_hz = sample_hz;
    ESP_LOGW(TAG,
             "M5GO Bottom still loads SCLK GPIO%d (infrared LED) and DIN GPIO%d (MAX4466). "
             "Leaving the lamps off does not lift those nets (P-0051). DOUT GPIO%d stays off I2S.",
             CONFIG_PORTULA_GPIO_I2S_BCLK, CONFIG_PORTULA_GPIO_I2S_DIN, CONFIG_PORTULA_GPIO_I2S_DOUT);
    return true;
}

static bool es8388_program(uint8_t gain, bool muted)
{
    portula_codec_write_t seq[16];
    gain = portula_gain_clamp(gain);
    s_gain = gain;
    s_muted = muted;
    int n = portula_es8388_writes(gain, muted, seq, 16);
    if (n < 0) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (reg_write(seq[i].reg, seq[i].val) != ESP_OK) {
            return false;
        }
        if (seq[i].delay_ms != 0) {
            vTaskDelay(pdMS_TO_TICKS(seq[i].delay_ms));
        }
    }
    return true;
}

bool portula_codec_open(uint8_t gain_step, bool muted)
{
    portula_codec_close();
    if (!pins_ready()) {
        ESP_LOGI(TAG, "codec pins unset");
        return false;
    }
    hold_dout_idle();

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = CONFIG_PORTULA_GPIO_I2C_SDA,
        .scl_io_num = CONFIG_PORTULA_GPIO_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = false,
    };
    if (i2c_new_master_bus(&bus_cfg, &s_bus) != ESP_OK) {
        ESP_LOGE(TAG, "i2c bus failed");
        s_bus = NULL;
        return false;
    }
    scan_bus();

    uint8_t addr = CONFIG_PORTULA_I2C_CODEC_ADDR;
    if (i2c_master_probe(s_bus, addr, 50) != ESP_OK) {
        ESP_LOGW(TAG, "ES8388 0x%02x did not ack", addr);
        portula_codec_close();
        return false;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 100000,
    };
    if (i2c_master_bus_add_device(s_bus, &dev_cfg, &s_codec) != ESP_OK) {
        portula_codec_close();
        return false;
    }
    if (!es8388_program(gain_step, muted)) {
        ESP_LOGE(TAG, "ES8388 program failed");
        portula_codec_close();
        return false;
    }
    if (!i2s_open(44100)) {
        ESP_LOGE(TAG, "i2s open failed");
        portula_codec_close();
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    /* ADC and microphone bias on. The DAC stays down until phase 2. */
    if (reg_write(0x03, portula_es8388_adc_power()) != ESP_OK) {
        portula_codec_close();
        return false;
    }
    s_ready = true;
    ESP_LOGI(TAG, "ES8388 slave, LIN1/RIN1, %lu Hz, gain step %u", (unsigned long)s_hz, s_gain);
    return true;
}

void portula_codec_close(void)
{
    s_ready = false;
    if (s_rx != NULL) {
        i2s_channel_disable(s_rx);
        i2s_del_channel(s_rx);
        s_rx = NULL;
    }
    if (s_codec != NULL && s_bus != NULL) {
        i2c_master_bus_rm_device(s_codec);
        s_codec = NULL;
    }
    if (s_bus != NULL) {
        i2c_del_master_bus(s_bus);
        s_bus = NULL;
    }
}

bool portula_codec_ready(void)
{
    return s_ready;
}

uint8_t portula_codec_gain_max(void)
{
    return portula_gain_max();
}

void portula_codec_set_gain(uint8_t step)
{
    s_gain = portula_gain_clamp(step);
    if (s_codec == NULL) {
        return;
    }
    reg_write(0x09, portula_pga_reg(s_gain));
}

void portula_codec_set_mute(bool muted)
{
    s_muted = muted;
    if (s_codec == NULL) {
        return;
    }
    reg_write(0x0F, portula_adc_ctrl(muted));
}

bool portula_codec_muted(void)
{
    return s_muted;
}

void portula_codec_set_rate(uint32_t sample_hz)
{
    if (!portula_rate_ok(sample_hz)) {
        return;
    }
    if (!s_ready || s_rx == NULL || s_hz == sample_hz) {
        s_hz = sample_hz;
        return;
    }
    i2s_channel_disable(s_rx);
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(sample_hz);
    clk.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_channel_reconfig_std_clock(s_rx, &clk) != ESP_OK) {
        ESP_LOGE(TAG, "i2s rate %lu failed", (unsigned long)sample_hz);
    } else {
        s_hz = sample_hz;
        ESP_LOGI(TAG, "i2s rate %lu", (unsigned long)s_hz);
    }
    i2s_channel_enable(s_rx);
}

esp_err_t portula_codec_read(void *pcm, size_t bytes, size_t *got)
{
    if (got != NULL) {
        *got = 0;
    }
    if (!s_ready || s_rx == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return i2s_channel_read(s_rx, pcm, bytes, got, pdMS_TO_TICKS(100));
}
