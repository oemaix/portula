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

/*
 * Bench pass for the ESP32-Audio-Kit V2.2 module labels (D-0029).
 * The V2.2 schematic is the kit pin map. Figure 7 labels the bit clock
 * and the I2C pair twice. This pass scans both, lets the codec drive
 * the bit clock while the ESP32 drives only MCLK on GPIO0, then counts
 * edges on GPIO35 while BCLK is GPIO27 and LRCK is GPIO25. Register 43
 * is written while register 2 is still held. Register 2 is released
 * only after register 3 and register 14 read back. It does not clock
 * GPIO5. A log from here does not close D-0017.
 */

#include "portula_a1s_pin_probe.h"

#include <stddef.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "portula_logic.h"

static const char *TAG = "a1s-pin-probe";

#define ACK_CAP 8

typedef struct {
    const char *name;
    gpio_num_t sda;
    gpio_num_t scl;
    int bclk;
} label_t;

typedef struct {
    const char *name;
    gpio_num_t pin;
    bool input_only;
} key_t;

typedef struct {
    bool bus_ok;
    bool overflow;
    int n;
    uint8_t addr[ACK_CAP];
} scan_t;

/* hardware.md: both Figure 7 readings. Neither is selected. */
static const label_t LABELS[] = {
    {"figure7-first", GPIO_NUM_18, GPIO_NUM_23, 5},
    {"figure7-second", GPIO_NUM_33, GPIO_NUM_32, 27},
};

/* hardware.md: V2.2 schematic. KEY2 follows DIP position 1. */
static const key_t KEYS[] = {
    {"KEY1", GPIO_NUM_36, true},
    {"KEY2", GPIO_NUM_13, false},
    {"KEY3", GPIO_NUM_19, false},
    {"KEY4", GPIO_NUM_23, false},
    {"KEY5", GPIO_NUM_18, false},
    {"KEY6", GPIO_NUM_5, false},
    {"J2", GPIO_NUM_39, true},
};

static const gpio_num_t QUIET[] = {
    GPIO_NUM_5, GPIO_NUM_18, GPIO_NUM_23, GPIO_NUM_27, GPIO_NUM_32, GPIO_NUM_33,
};

static void quiet_candidates(void)
{
    for (size_t i = 0; i < sizeof(QUIET) / sizeof(QUIET[0]); i++) {
        gpio_reset_pin(QUIET[i]);
        gpio_config_t io = {
            .pin_bit_mask = 1ULL << QUIET[i],
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io);
    }
}

static bool only_codec_range(const scan_t *scan)
{
    if (!scan->bus_ok || scan->overflow || scan->n < 1) {
        return false;
    }
    for (int i = 0; i < scan->n && i < ACK_CAP; i++) {
        if (scan->addr[i] != 0x10 && scan->addr[i] != 0x11) {
            return false;
        }
    }
    return true;
}

static bool silent(const scan_t *scan)
{
    return scan->bus_ok && !scan->overflow && scan->n == 0;
}

static void scan_pair(const label_t *label, bool internal_pullup, scan_t *out)
{
    const char *pass = internal_pullup ? "internal-pullup-assist" : "module-pullups-only";
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = label->sda,
        .scl_io_num = label->scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = internal_pullup,
    };

    out->bus_ok = false;
    out->overflow = false;
    out->n = 0;
    ESP_LOGI(TAG, "i2c %s SDA %d SCL %d pass %s", label->name, (int)label->sda, (int)label->scl, pass);
    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
        ESP_LOGE(TAG, "i2c bus failed");
        quiet_candidates();
        return;
    }
    out->bus_ok = true;
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 20) != ESP_OK) {
            continue;
        }
        ESP_LOGI(TAG, "i2c ack 0x%02x", addr);
        if (addr == 0x10 || addr == 0x11) {
            ESP_LOGI(TAG, "address 0x%02x is 001000 plus AD0. CE is not measured", addr);
        }
        if (out->n < ACK_CAP) {
            out->addr[out->n++] = addr;
        } else {
            out->overflow = true;
        }
    }
    i2c_del_master_bus(bus);
    quiet_candidates();
    if (out->overflow) {
        ESP_LOGW(TAG, "i2c %s pass %s stored %d acks and saw more", label->name, pass, ACK_CAP);
    }
    ESP_LOGI(TAG, "i2c %s pass %s done, %d ack", label->name, pass, out->n);
}

static void report(const scan_t primary[2], const scan_t assist[2])
{
    for (int i = 0; i < 2; i++) {
        int other = 1 - i;
        if (!only_codec_range(&primary[i]) || !only_codec_range(&assist[i])) {
            continue;
        }
        if (!silent(&primary[other]) || !silent(&assist[other])) {
            continue;
        }
        ESP_LOGI(TAG,
                 "result: %s answered at 001000+AD0 on both passes. The other pair was silent. "
                 "Bit clock follows as its own trial.",
                 LABELS[i].name);
        return;
    }
    ESP_LOGI(TAG, "result: inconclusive. Neither Figure 7 label is selected.");
}

#define CODEC_ADDR 0x10
#define CLOCK_READS 6

typedef struct {
    bool opened;
    int timeouts;
    int samples;
    int changed;
    int16_t lo;
    int16_t hi;
    int edges35;
    int edges27;
    int edges25;
} clock_stat_t;

static esp_err_t reg_write(i2c_master_dev_handle_t codec, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(codec, buf, sizeof(buf), 50);
}

static bool program_codec(i2c_master_dev_handle_t codec)
{
    portula_codec_write_t seq[16];
    int n = portula_es8388_writes(PORTULA_GAIN_MAX, false, seq, 16);
    if (n < 0) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (reg_write(codec, seq[i].reg, seq[i].val) != ESP_OK) {
            return false;
        }
        if (seq[i].delay_ms != 0) {
            vTaskDelay(pdMS_TO_TICKS(seq[i].delay_ms));
        }
    }
    return true;
}

static esp_err_t reg_read(i2c_master_dev_handle_t codec, uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(codec, &reg, 1, val, 1, 50);
}

static void read_back(i2c_master_dev_handle_t codec, uint8_t reg, uint8_t expect)
{
    uint8_t got = 0;
    if (reg_read(codec, reg, &got) != ESP_OK) {
        ESP_LOGE(TAG, "read 0x%02x failed", reg);
        return;
    }
    ESP_LOGI(TAG, "read 0x%02x got 0x%02x expect 0x%02x", reg, got, expect);
}

static void release_clock_pins(gpio_num_t bclk)
{
    const gpio_num_t pins[] = {GPIO_NUM_0, GPIO_NUM_25, GPIO_NUM_35, bclk};
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
        gpio_reset_pin(pins[i]);
    }
}

static int count_edges(gpio_num_t pin);

static i2s_chan_handle_t open_asdout_clocks(void)
{
    i2s_chan_handle_t rx = NULL;
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 6;
    chan.dma_frame_num = 128;
    if (i2s_new_channel(&chan, NULL, &rx) != ESP_OK) {
        ESP_LOGE(TAG, "asdout i2s channel failed");
        return NULL;
    }
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = GPIO_NUM_0,
            .bclk = GPIO_NUM_27,
            .ws = GPIO_NUM_25,
            .dout = I2S_GPIO_UNUSED,
            .din = GPIO_NUM_35,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_channel_init_std_mode(rx, &std) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) {
        ESP_LOGE(TAG, "asdout i2s enable failed");
        i2s_del_channel(rx);
        release_clock_pins(GPIO_NUM_27);
        return NULL;
    }
    return rx;
}

static void close_asdout_clocks(i2s_chan_handle_t rx)
{
    if (rx == NULL) {
        return;
    }
    i2s_channel_disable(rx);
    i2s_del_channel(rx);
    release_clock_pins(GPIO_NUM_27);
}

/* Register 43 while register 2 is still the hold value. The default
 * leaves the ADC word clock on a pin this package does not have (P-0077). */
static void share_lrck(i2c_master_dev_handle_t codec)
{
    if (reg_write(codec, 0x2B, portula_es8388_same_lrck()) != ESP_OK) {
        ESP_LOGE(TAG, "same lrck write failed");
    }
    read_back(codec, 0x2B, portula_es8388_same_lrck());
}

/* Reg 16 and 17 default to 0xC0, which is -96 dB. Reg 15 bit 5 ramps that
 * change by 0.5 dB per 4 LRCK, so a written 0x00 stays silent until LRCK
 * has run. Reg 14 defaults to both high-pass filters on, and a quiet input
 * is then an all-zero code. An all-zero code holds ASDOUT low. Register 2
 * stays at the hold value until register 3 and 14 read back. Releasing it
 * earlier, or leaving it held, keeps GPIO35 low (P-0065, P-0082). */
static void arm_asdout(i2c_master_dev_handle_t codec)
{
    bool levels_ok = false;

    for (int attempt = 0; attempt < 3 && !levels_ok; attempt++) {
        uint8_t r03 = 0xFF;
        uint8_t r0e = 0xFF;

        if (attempt != 0) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        if (reg_write(codec, 0x03, portula_es8388_adc_power()) != ESP_OK ||
            reg_write(codec, 0x0B, 0x00) != ESP_OK || reg_write(codec, 0x0E, 0x00) != ESP_OK ||
            reg_write(codec, 0x0F, portula_adc_ctrl(false)) != ESP_OK || reg_write(codec, 0x10, 0x00) != ESP_OK ||
            reg_write(codec, 0x11, 0x00) != ESP_OK) {
            ESP_LOGE(TAG, "asdout level write failed");
        }
        vTaskDelay(pdMS_TO_TICKS(20));
        if (reg_read(codec, 0x03, &r03) == ESP_OK && reg_read(codec, 0x0E, &r0e) == ESP_OK &&
            portula_es8388_levels_ready(r03, r0e)) {
            levels_ok = true;
        }
    }
    read_back(codec, 0x03, portula_es8388_adc_power());
    read_back(codec, 0x0E, 0x00);
    read_back(codec, 0x0F, portula_adc_ctrl(false));
    read_back(codec, 0x10, 0x00);
    read_back(codec, 0x11, 0x00);
    if (!levels_ok) {
        ESP_LOGW(TAG, "adc digital stays held");
        return;
    }
    /* Bit 7 stays clear. 0xC5 stalls this bus (P-0076). */
    if (reg_write(codec, 0x02, portula_es8388_dig_run()) != ESP_OK) {
        ESP_LOGW(TAG, "adc digital release missed");
        return;
    }
    read_back(codec, 0x02, portula_es8388_dig_run());
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_LOGI(TAG, "soft ramp off, high-pass off, ADC volume 0 dB, digital running");
}

static clock_stat_t capture_asdout(i2c_master_dev_handle_t codec, i2s_chan_handle_t rx, const char *name)
{
    clock_stat_t stat = {
        .opened = rx != NULL,
        .timeouts = 0,
        .samples = 0,
        .changed = 0,
        .lo = 0,
        .hi = 0,
        .edges35 = 0,
        .edges27 = 0,
        .edges25 = 0,
    };
    ESP_LOGI(TAG, "asdout %s. BCLK GPIO27, LRCK GPIO25, DIN GPIO35. GPIO5 is not clocked", name);
    if (rx == NULL) {
        return stat;
    }
    if (reg_write(codec, 0x03, portula_es8388_adc_power()) != ESP_OK) {
        ESP_LOGE(TAG, "asdout %s adc power failed", name);
    }
    read_back(codec, 0x03, portula_es8388_adc_power());
    vTaskDelay(pdMS_TO_TICKS(50));
    stat.edges35 = count_edges(GPIO_NUM_35);
    stat.edges27 = count_edges(GPIO_NUM_27);
    stat.edges25 = count_edges(GPIO_NUM_25);
    ESP_LOGI(TAG, "asdout %s GPIO35 edges %d level %d", name, stat.edges35, gpio_get_level(GPIO_NUM_35));
    ESP_LOGI(TAG, "asdout %s GPIO27 edges %d level %d", name, stat.edges27, gpio_get_level(GPIO_NUM_27));
    ESP_LOGI(TAG, "asdout %s GPIO25 edges %d level %d", name, stat.edges25, gpio_get_level(GPIO_NUM_25));
    bool have_first = false;
    int16_t first = 0;
    for (int n = 0; n < CLOCK_READS; n++) {
        int16_t buf[128];
        size_t got = 0;
        esp_err_t err = i2s_channel_read(rx, buf, sizeof(buf), &got, pdMS_TO_TICKS(100));
        if (err != ESP_OK || got < sizeof(int16_t)) {
            stat.timeouts++;
            continue;
        }
        int count = (int)(got / sizeof(int16_t));
        for (int i = 0; i < count; i++) {
            if (!have_first) {
                first = buf[i];
                stat.lo = buf[i];
                stat.hi = buf[i];
                have_first = true;
            }
            if (buf[i] != first) {
                stat.changed++;
            }
            if (buf[i] < stat.lo) {
                stat.lo = buf[i];
            }
            if (buf[i] > stat.hi) {
                stat.hi = buf[i];
            }
        }
        stat.samples += count;
    }
    ESP_LOGI(TAG, "asdout %s samples %d changed %d timeouts %d lo %d hi %d", name, stat.samples, stat.changed,
             stat.timeouts, (int)stat.lo, (int)stat.hi);
    return stat;
}

static int count_edges(gpio_num_t pin)
{
    int last = gpio_get_level(pin);
    int edges = 0;
    for (int i = 0; i < 100000; i++) {
        int level = gpio_get_level(pin);
        if (level != last) {
            edges++;
            last = level;
        }
    }
    return edges;
}

static void listen_master(i2c_master_dev_handle_t codec)
{
    i2s_chan_handle_t rx = NULL;
    int edges27 = 0;
    int edges5 = 0;
    int edges25 = 0;
    int word27 = 0;
    int word25 = 0;
    bool counted = false;
    bool adc_up = false;
    bool dac_up = false;

    /* Register 8 bit 7 is MSC. 1 is master. 0x80 is the Rev 5.0 default. */
    if (reg_write(codec, 0x08, 0x80) != ESP_OK) {
        ESP_LOGE(TAG, "master listen aborted. register 0x08 write failed");
        return;
    }
    read_back(codec, 0x08, 0x80);
    ESP_LOGI(TAG, "master listen. ESP32 drives MCLK GPIO0 only. Leave KEY6 up");
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&chan, NULL, &rx) != ESP_OK) {
        ESP_LOGE(TAG, "master listen i2s channel failed");
    } else {
        i2s_std_config_t std = {
            .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
            .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
            .gpio_cfg = {
                .mclk = GPIO_NUM_0,
                .bclk = I2S_GPIO_UNUSED,
                .ws = I2S_GPIO_UNUSED,
                .dout = I2S_GPIO_UNUSED,
                .din = I2S_GPIO_UNUSED,
                .invert_flags = {
                    .mclk_inv = false,
                    .bclk_inv = false,
                    .ws_inv = false,
                },
            },
        };
        std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
        if (i2s_channel_init_std_mode(rx, &std) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) {
            ESP_LOGE(TAG, "master listen mclk failed");
            i2s_del_channel(rx);
            gpio_reset_pin(GPIO_NUM_0);
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
            const gpio_num_t watch[] = {GPIO_NUM_27, GPIO_NUM_5, GPIO_NUM_25};
            for (size_t i = 0; i < sizeof(watch) / sizeof(watch[0]); i++) {
                gpio_config_t io = {
                    .pin_bit_mask = 1ULL << watch[i],
                    .mode = GPIO_MODE_INPUT,
                    .pull_up_en = GPIO_PULLUP_DISABLE,
                    .pull_down_en = GPIO_PULLDOWN_DISABLE,
                    .intr_type = GPIO_INTR_DISABLE,
                };
                gpio_reset_pin(watch[i]);
                gpio_config(&io);
            }
            /* Reg 3 default 0xFC leaves both ADCs down. Reg 0 is 0x16, so LRCM is 0
             * and Rev 5.0 disables ALRCK until an ADC is up. The pin is one LRCK. */
            adc_up = reg_write(codec, 0x03, portula_es8388_adc_power()) == ESP_OK;
            read_back(codec, 0x03, portula_es8388_adc_power());
            if (!adc_up) {
                ESP_LOGE(TAG, "master listen adc power failed");
            } else {
                ESP_LOGI(TAG, "ADC up, DAC still down. LRCM is 0");
            }
            edges27 = count_edges(GPIO_NUM_27);
            edges5 = count_edges(GPIO_NUM_5);
            edges25 = count_edges(GPIO_NUM_25);
            word27 = edges27;
            word25 = edges25;
            ESP_LOGI(TAG, "master GPIO27 edges %d level %d", edges27, gpio_get_level(GPIO_NUM_27));
            ESP_LOGI(TAG, "master GPIO5 edges %d level %d", edges5, gpio_get_level(GPIO_NUM_5));
            ESP_LOGI(TAG, "master GPIO25 edges %d level %d", edges25, gpio_get_level(GPIO_NUM_25));
            if (adc_up && portula_a1s_clock_running(edges27) && !portula_a1s_clock_running(edges25)) {
                /* Reg 4 value 0x00 powers both DACs and leaves LOUT and ROUT off. */
                dac_up = reg_write(codec, 0x04, 0x00) == ESP_OK;
                read_back(codec, 0x04, 0x00);
                if (!dac_up) {
                    ESP_LOGE(TAG, "master listen dac power failed");
                } else {
                    ESP_LOGI(TAG, "DAC up, outputs left off");
                }
                word27 = count_edges(GPIO_NUM_27);
                word25 = count_edges(GPIO_NUM_25);
                ESP_LOGI(TAG, "master DAC GPIO27 edges %d level %d", word27, gpio_get_level(GPIO_NUM_27));
                ESP_LOGI(TAG, "master DAC GPIO25 edges %d level %d", word25, gpio_get_level(GPIO_NUM_25));
            }
            i2s_channel_disable(rx);
            i2s_del_channel(rx);
            gpio_reset_pin(GPIO_NUM_0);
            counted = true;
        }
    }
    if (reg_write(codec, 0x08, 0x00) != ESP_OK) {
        ESP_LOGE(TAG, "restore slave register 0x08 failed");
    }
    read_back(codec, 0x08, 0x00);
    if (dac_up) {
        if (reg_write(codec, 0x04, 0xC0) != ESP_OK) {
            ESP_LOGE(TAG, "restore dac register 0x04 failed");
        }
        read_back(codec, 0x04, 0xC0);
    }
    if (!counted) {
        return;
    }
    switch (portula_a1s_master_result(edges27, edges5, edges25)) {
    case PORTULA_A1S_MASTER_GPIO27:
        ESP_LOGI(TAG, "master result: GPIO27 is toggling. GPIO5 is not.");
        break;
    case PORTULA_A1S_MASTER_GPIO5:
        ESP_LOGI(TAG, "master result: GPIO5 is toggling. GPIO27 is not.");
        break;
    case PORTULA_A1S_MASTER_STILL:
        ESP_LOGI(TAG, "master result: inconclusive. GPIO27, GPIO5, and GPIO25 stayed still.");
        break;
    case PORTULA_A1S_MASTER_UNSPLIT:
        ESP_LOGI(TAG, "master result: inconclusive. Neither candidate is selected.");
        break;
    }
    if (!adc_up) {
        ESP_LOGI(TAG, "word result: inconclusive. ADC power failed.");
        return;
    }
    if (portula_a1s_clock_running(word25) && portula_a1s_clock_running(word27)) {
        ESP_LOGI(TAG, "word result: GPIO25 is toggling.");
        return;
    }
    if (portula_a1s_clock_running(word27)) {
        ESP_LOGI(TAG, "word result: GPIO25 stayed still while GPIO27 toggled.");
        return;
    }
    ESP_LOGI(TAG, "word result: inconclusive. GPIO27 was still.");
}

static void select_input(i2c_master_dev_handle_t codec, uint8_t val, const char *name)
{
    if (reg_write(codec, 0x0A, val) != ESP_OK) {
        ESP_LOGE(TAG, "input %s write failed", name);
        return;
    }
    read_back(codec, 0x0A, val);
    ESP_LOGI(TAG, "input %s", name);
}

static void report_asdout(const clock_stat_t *in1, const clock_stat_t *in2)
{
    portula_a1s_asdout_t first = portula_a1s_asdout_result(in1->edges35, in1->edges27, in1->edges25);
    portula_a1s_asdout_t second = portula_a1s_asdout_result(in2->edges35, in2->edges27, in2->edges25);
    if (first == PORTULA_A1S_ASDOUT_TOGGLE || second == PORTULA_A1S_ASDOUT_TOGGLE) {
        ESP_LOGI(TAG, "asdout result: GPIO35 is toggling.");
        return;
    }
    if (first == PORTULA_A1S_ASDOUT_STILL || second == PORTULA_A1S_ASDOUT_STILL) {
        ESP_LOGI(TAG, "asdout result: GPIO35 stayed still while GPIO27 and GPIO25 ran.");
        return;
    }
    ESP_LOGI(TAG, "asdout result: inconclusive. The clocks were still.");
}

static void clock_candidates(void)
{
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_dev_handle_t codec = NULL;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_33,
        .scl_io_num = GPIO_NUM_32,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = false,
    };
    clock_stat_t in1 = {0};
    clock_stat_t in2 = {0};

    ESP_LOGI(TAG, "asdout test uses BCLK GPIO27, LRCK GPIO25, DIN GPIO35. GPIO5 is not clocked");
    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK || i2c_master_probe(bus, CODEC_ADDR, 50) != ESP_OK) {
        ESP_LOGE(TAG, "bclk test aborted. 0x10 did not ack on SDA 33 SCL 32");
        if (bus != NULL) {
            i2c_del_master_bus(bus);
        }
        quiet_candidates();
        return;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = CODEC_ADDR,
        .scl_speed_hz = 100000,
    };
    if (i2c_master_bus_add_device(bus, &dev_cfg, &codec) != ESP_OK || !program_codec(codec)) {
        ESP_LOGE(TAG, "bclk test aborted. ES8388 program failed");
        if (codec != NULL) {
            i2c_master_bus_rm_device(codec);
        }
        i2c_del_master_bus(bus);
        quiet_candidates();
        return;
    }
    read_back(codec, 0x09, portula_pga_reg(PORTULA_GAIN_MAX));
    read_back(codec, 0x0C, 0x0C);
    read_back(codec, 0x0B, 0x00);
    read_back(codec, 0x0F, portula_adc_ctrl(false));
    listen_master(codec);
    share_lrck(codec);
    ESP_LOGI(TAG, "ASDOUT edges start in 8 s. A tone into J1 is optional");
    vTaskDelay(pdMS_TO_TICKS(8000));
    i2s_chan_handle_t rx = open_asdout_clocks();
    if (rx != NULL) {
        arm_asdout(codec);
    }
    select_input(codec, 0x00, "LINPUT1/RINPUT1");
    in1 = capture_asdout(codec, rx, "LINPUT1");
    /* Register 10 bits 7:6 and 5:4. 01 is LINPUT2 and RINPUT2. Rev 5.0. */
    select_input(codec, 0x50, "LINPUT2/RINPUT2");
    in2 = capture_asdout(codec, rx, "LINPUT2");
    close_asdout_clocks(rx);
    report_asdout(&in1, &in2);
    i2c_master_bus_rm_device(codec);
    i2c_del_master_bus(bus);
    quiet_candidates();
    ESP_LOGI(TAG, "GPIO0 released");
}

static void configure_keys(void)
{
    for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
        gpio_config_t io = {
            .pin_bit_mask = 1ULL << KEYS[i].pin,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = KEYS[i].input_only ? GPIO_PULLUP_DISABLE : GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        esp_err_t err = gpio_config(&io);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "%s GPIO%d config failed: %s", KEYS[i].name, (int)KEYS[i].pin, esp_err_to_name(err));
        }
    }
    ESP_LOGI(TAG, "GPIO36 and GPIO39 are input-only and have no internal pull-up");
}

static void watch_keys(void)
{
    int last[sizeof(KEYS) / sizeof(KEYS[0])];
    const int n = (int)(sizeof(KEYS) / sizeof(KEYS[0]));

    configure_keys();
    for (int i = 0; i < n; i++) {
        last[i] = gpio_get_level(KEYS[i].pin);
        ESP_LOGI(TAG, "%s GPIO%d level %d", KEYS[i].name, (int)KEYS[i].pin, last[i]);
    }
    ESP_LOGI(TAG,
             "press one key at a time. KEY2 is present only while DIP position 1 is the only GPIO13 position that is ON");
    while (true) {
        for (int i = 0; i < n; i++) {
            int level = gpio_get_level(KEYS[i].pin);
            if (level == last[i]) {
                continue;
            }
            last[i] = level;
            ESP_LOGI(TAG, "%s GPIO%d level %d", KEYS[i].name, (int)KEYS[i].pin, level);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void portula_a1s_pin_probe(void)
{
    scan_t primary[2];
    scan_t assist[2];

    ESP_LOGI(TAG, "Audio Kit pin probe. I2C is read before either bit clock is driven");
    ESP_LOGI(TAG, "ShutDown GPIO21, the LEDs, DSDIN, and the Waveshare wires are not driven");
    ESP_LOGI(TAG, "this log does not close D-0017");
    ESP_LOGI(TAG, "kit schematic: KEY1 36, KEY2 13, KEY3 19, KEY4 23, KEY5 18, KEY6 5, J2 switch 39");
    ESP_LOGI(TAG, "both labels: MCLK 0, LRCK 25, DSDIN 26, ASDOUT 35");
    ESP_LOGI(TAG, "first label: SCLK 5, SCL 23, SDA 18");
    ESP_LOGI(TAG, "second label: SCLK 27, SCL 32, SDA 33");

    quiet_candidates();
    for (int i = 0; i < 2; i++) {
        scan_pair(&LABELS[i], false, &primary[i]);
        scan_pair(&LABELS[i], true, &assist[i]);
    }
    report(primary, assist);
    clock_candidates();
    watch_keys();
}
