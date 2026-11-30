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
static i2s_chan_handle_t s_tx;
static bool s_ready;
static bool s_muted;
static uint8_t s_gain;
static uint32_t s_hz;

static bool pin_ok(int pin)
{
    return pin >= 0 && pin <= 39;
}

static int edge_count(int pin)
{
    if (!pin_ok(pin)) {
        return 0;
    }
    int last = gpio_get_level(pin);
    int edges = 0;
    for (int i = 0; i < 4000; i++) {
        int now = gpio_get_level(pin);
        if (now != last) {
            edges++;
            last = now;
        }
    }
    return edges;
}

static esp_err_t reg_write(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    esp_err_t err = i2c_master_transmit(s_codec, buf, sizeof(buf), 50);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "reg %02x=%02x failed %s", reg, val, esp_err_to_name(err));
    }
    return err;
}

static bool reg_read(uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(s_codec, &reg, 1, val, 1, 50) == ESP_OK;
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

static bool pins_ready(bool playback)
{
    int data = playback ? CONFIG_PORTULA_GPIO_I2S_DOUT : CONFIG_PORTULA_GPIO_I2S_DIN;
    return pin_ok(CONFIG_PORTULA_GPIO_I2C_SDA) && pin_ok(CONFIG_PORTULA_GPIO_I2C_SCL) &&
           pin_ok(CONFIG_PORTULA_GPIO_I2S_MCLK) && pin_ok(CONFIG_PORTULA_GPIO_I2S_BCLK) &&
           pin_ok(CONFIG_PORTULA_GPIO_I2S_WS) && pin_ok(data) && CONFIG_PORTULA_I2C_CODEC_ADDR != 0;
}

static i2s_chan_handle_t i2s_chan(void)
{
    return s_tx != NULL ? s_tx : s_rx;
}

static void i2s_drop(i2s_chan_handle_t *chan)
{
    if (chan == NULL || *chan == NULL) {
        return;
    }
    i2s_channel_disable(*chan);
    i2s_del_channel(*chan);
    *chan = NULL;
}

static bool i2s_open(uint32_t sample_hz, bool playback)
{
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    /* One AAC frame is 1024 samples. The queue has to hold that frame and the encode (P-0087). */
    chan.dma_desc_num = PORTULA_I2S_DMA_DESC;
    chan.dma_frame_num = PORTULA_I2S_DMA_FRAMES;
    i2s_chan_handle_t *slot = playback ? &s_tx : &s_rx;
    if (i2s_new_channel(&chan, playback ? &s_tx : NULL, playback ? NULL : &s_rx) != ESP_OK) {
        *slot = NULL;
        return false;
    }

    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_hz),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_MCLK,
            .bclk = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_BCLK,
            .ws = (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_WS,
            .dout = playback ? (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_DOUT : I2S_GPIO_UNUSED,
            .din = playback ? I2S_GPIO_UNUSED : (gpio_num_t)CONFIG_PORTULA_GPIO_I2S_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    if (i2s_channel_init_std_mode(*slot, &std) != ESP_OK || i2s_channel_enable(*slot) != ESP_OK) {
        i2s_drop(slot);
        return false;
    }
    s_hz = sample_hz;
    if (playback) {
#if defined(CONFIG_PORTULA_BOARD_CORE_BASIC)
        ESP_LOGW(TAG, "DOUT GPIO%d clocks the M5GO Bottom lamps (P-0051).", CONFIG_PORTULA_GPIO_I2S_DOUT);
#else
        ESP_LOGI(TAG, "i2s tx mclk %d bclk %d ws %d dout %d", CONFIG_PORTULA_GPIO_I2S_MCLK,
                 CONFIG_PORTULA_GPIO_I2S_BCLK, CONFIG_PORTULA_GPIO_I2S_WS, CONFIG_PORTULA_GPIO_I2S_DOUT);
#endif
        return true;
    }
#if defined(CONFIG_PORTULA_BOARD_CORE_BASIC)
    ESP_LOGW(TAG,
             "M5GO Bottom still loads SCLK GPIO%d (infrared LED) and DIN GPIO%d (MAX4466). "
             "Leaving the lamps off does not lift those nets (P-0051). DOUT GPIO%d stays off I2S.",
             CONFIG_PORTULA_GPIO_I2S_BCLK, CONFIG_PORTULA_GPIO_I2S_DIN, CONFIG_PORTULA_GPIO_I2S_DOUT);
#else
    ESP_LOGI(TAG, "i2s rx mclk %d bclk %d ws %d din %d", CONFIG_PORTULA_GPIO_I2S_MCLK,
             CONFIG_PORTULA_GPIO_I2S_BCLK, CONFIG_PORTULA_GPIO_I2S_WS, CONFIG_PORTULA_GPIO_I2S_DIN);
#endif
    return true;
}

static void open_module_mic(void)
{
    /* Register 0x00 on the module STM32: 0 closes the microphone, 1 opens it.
     * Default is open. Do not write the flash save register (P-0053). */
    if (i2c_master_probe(s_bus, 0x33, 50) != ESP_OK) {
        return;
    }
    i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x33,
        .scl_speed_hz = 100000,
    };
    i2c_master_dev_handle_t stm = NULL;
    if (i2c_master_bus_add_device(s_bus, &dev, &stm) != ESP_OK) {
        return;
    }
    uint8_t reg = 0x00;
    uint8_t val = 0;
    if (i2c_master_transmit_receive(stm, &reg, 1, &val, 1, 50) == ESP_OK) {
        if (val == 1) {
            ESP_LOGI(TAG, "module mic open");
        } else {
            uint8_t wr[2] = {0x00, 0x01};
            if (i2c_master_transmit(stm, wr, sizeof(wr), 50) == ESP_OK) {
                ESP_LOGI(TAG, "module mic was %u, set open", val);
            } else {
                ESP_LOGW(TAG, "module mic was %u, open failed", val);
            }
        }
    } else {
        ESP_LOGW(TAG, "module mic read failed");
    }
    i2c_master_bus_rm_device(stm);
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

static bool bus_open(void)
{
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
    return true;
}

static bool write_seq(const portula_codec_write_t *seq, int n)
{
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

static bool release_digital(uint8_t run)
{
    uint8_t r02 = 0;
    if (reg_write(0x02, run) != ESP_OK) {
        ESP_LOGW(TAG, "digital release missed");
        return false;
    }
    if (reg_read(0x02, &r02)) {
        ESP_LOGI(TAG, "es8388 run 02=%02x", r02);
    }
    return true;
}

bool portula_codec_open(uint8_t gain_step, bool muted)
{
    portula_codec_close();
    if (!pins_ready(false)) {
        ESP_LOGI(TAG, "codec pins unset");
        return false;
    }
    hold_dout_idle();

    if (!bus_open()) {
        return false;
    }
    if (!es8388_program(gain_step, muted)) {
        ESP_LOGE(TAG, "ES8388 program failed");
        portula_codec_close();
        return false;
    }
    open_module_mic();
    /* Same LRCK while the digital block is still held (P-0077). */
    if (reg_write(0x2B, portula_es8388_same_lrck()) != ESP_OK) {
        ESP_LOGW(TAG, "same lrck not set");
    }
    if (!i2s_open(44100, false)) {
        ESP_LOGE(TAG, "i2s open failed");
        portula_codec_close();
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    /* Volume and high-pass while register 2 is still the hold value. A single
     * miss used to release the digital block with the ADC still down (P-0082). */
    bool levels_ok = false;
    for (int attempt = 0; attempt < 3 && !levels_ok; attempt++) {
        if (attempt != 0) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        reg_write(0x03, portula_es8388_adc_power());
        reg_write(0x0B, 0x00);
        reg_write(0x0E, 0x00);
        reg_write(0x0F, portula_adc_ctrl(muted));
        reg_write(0x10, 0x00);
        reg_write(0x11, 0x00);
        vTaskDelay(pdMS_TO_TICKS(20));
        uint8_t r03 = 0xFF;
        uint8_t r0e = 0xFF;
        if (reg_read(0x03, &r03) && reg_read(0x0E, &r0e) && portula_es8388_levels_ready(r03, r0e)) {
            levels_ok = true;
        }
    }
    if (!levels_ok) {
        ESP_LOGW(TAG, "ES8388 level write missed");
    }
    uint8_t r02 = 0;
    uint8_t r08 = 0;
    uint8_t r2b = 0;
    uint8_t r03 = 0;
    uint8_t r0b = 0;
    uint8_t r0e = 0;
    uint8_t r0f = 0;
    uint8_t r10 = 0;
    if (reg_read(0x02, &r02) && reg_read(0x08, &r08) && reg_read(0x2B, &r2b) && reg_read(0x03, &r03) &&
        reg_read(0x0B, &r0b) && reg_read(0x0E, &r0e) && reg_read(0x0F, &r0f) && reg_read(0x10, &r10)) {
        ESP_LOGI(TAG, "es8388 02=%02x 08=%02x 2b=%02x 03=%02x 0b=%02x 0e=%02x 0f=%02x 10=%02x", r02, r08, r2b,
                 r03, r0b, r0e, r0f, r10);
    } else {
        ESP_LOGW(TAG, "es8388 readback failed");
    }
    ESP_LOGI(TAG, "i2s edges mclk %d bclk %d ws %d din %d", edge_count(CONFIG_PORTULA_GPIO_I2S_MCLK),
             edge_count(CONFIG_PORTULA_GPIO_I2S_BCLK), edge_count(CONFIG_PORTULA_GPIO_I2S_WS),
             edge_count(CONFIG_PORTULA_GPIO_I2S_DIN));
    /* Bit 7 stays clear. Release only after register 3 and 14 read back (P-0082). */
    if (!levels_ok) {
        ESP_LOGW(TAG, "adc digital stays held");
    } else {
        release_digital(portula_es8388_dig_run());
    }
    s_ready = true;
    ESP_LOGI(TAG, "ES8388 slave, LIN1/RIN1, %lu Hz, gain step %u, adc 0 dB", (unsigned long)s_hz,
             s_gain);
    return true;
}

bool portula_codec_play(uint8_t level_step, bool muted)
{
#if defined(CONFIG_PORTULA_BOARD_A1S)
    const bool lout1 = true;
#else
    const bool lout1 = false;
#endif
    portula_codec_write_t seq[15];
    int n;
    portula_codec_close();
    if (!pins_ready(true)) {
        ESP_LOGI(TAG, "codec pins unset");
        return false;
    }
    if (!bus_open()) {
        return false;
    }
    level_step = portula_gain_clamp(level_step);
    s_gain = level_step;
    s_muted = muted;
    n = portula_es8388_play_writes(lout1, level_step, seq, 15);
    if (n < 0 || !write_seq(seq, n)) {
        ESP_LOGE(TAG, "ES8388 playback program failed");
        portula_codec_close();
        return false;
    }
    if (muted) {
        reg_write(0x1A, portula_dac_silence());
        reg_write(0x1B, portula_dac_silence());
    }
    if (reg_write(0x2B, portula_es8388_same_lrck()) != ESP_OK) {
        ESP_LOGW(TAG, "same lrck not set");
    }
    if (!i2s_open(44100, true)) {
        ESP_LOGE(TAG, "i2s open failed");
        portula_codec_close();
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!release_digital(portula_es8388_dac_run())) {
        portula_codec_close();
        return false;
    }
    s_ready = true;
    ESP_LOGI(TAG, "ES8388 slave, %s, %lu Hz, level step %u", lout1 ? "LOUT1/ROUT1" : "LOUT2/ROUT2",
             (unsigned long)s_hz, s_gain);
    return true;
}

void portula_codec_close(void)
{
    s_ready = false;
    i2s_drop(&s_rx);
    i2s_drop(&s_tx);
    if (s_codec != NULL && s_bus != NULL) {
        i2c_master_bus_rm_device(s_codec);
        s_codec = NULL;
    }
    if (s_bus != NULL) {
        i2c_del_master_bus(s_bus);
        s_bus = NULL;
    }
    hold_dout_idle();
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
    if (s_tx != NULL) {
        uint8_t vol = s_muted ? portula_dac_silence() : portula_dac_vol(s_gain);
        reg_write(0x1A, vol);
        reg_write(0x1B, vol);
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
    if (s_tx != NULL) {
        uint8_t vol = muted ? portula_dac_silence() : portula_dac_vol(s_gain);
        reg_write(0x1A, vol);
        reg_write(0x1B, vol);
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
    i2s_chan_handle_t chan;
    if (!portula_rate_ok(sample_hz)) {
        return;
    }
    chan = i2s_chan();
    if (!s_ready || chan == NULL || s_hz == sample_hz) {
        s_hz = sample_hz;
        return;
    }
    i2s_channel_disable(chan);
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(sample_hz);
    clk.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_channel_reconfig_std_clock(chan, &clk) != ESP_OK) {
        ESP_LOGE(TAG, "i2s rate %lu failed", (unsigned long)sample_hz);
    } else {
        s_hz = sample_hz;
        ESP_LOGI(TAG, "i2s rate %lu", (unsigned long)s_hz);
    }
    i2s_channel_enable(chan);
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

esp_err_t portula_codec_write(const void *pcm, size_t bytes)
{
    const uint8_t *p = pcm;
    if (!s_ready || s_tx == NULL || pcm == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    while (bytes > 0) {
        size_t wrote = 0;
        esp_err_t err = i2s_channel_write(s_tx, p, bytes, &wrote, pdMS_TO_TICKS(100));
        if (err != ESP_OK) {
            return err;
        }
        if (wrote == 0) {
            return ESP_ERR_TIMEOUT;
        }
        p += wrote;
        bytes -= wrote;
    }
    return ESP_OK;
}

void portula_codec_drain(void)
{
    if (!s_ready || s_rx == NULL) {
        return;
    }
    uint8_t dump[512];
    for (int i = 0; i < 8; i++) {
        size_t got = 0;
        if (i2s_channel_read(s_rx, dump, sizeof(dump), &got, 0) != ESP_OK || got < sizeof(dump)) {
            break;
        }
    }
}
