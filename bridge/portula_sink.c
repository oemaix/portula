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

#include "portula_a2dp.h"

#include <string.h>

#include "esp_aac_dec.h"
#include "esp_audio_dec.h"
#include "esp_audio_dec_default.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_sbc_dec.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "portula_codec.h"

static const char *TAG = "portula-sink";

#define PORTULA_SINK_SLOTS 4
#define PORTULA_SINK_FRAME 1536
/* The codec note asks for about 20 KB on the task that runs a decoder. */
#define PORTULA_DECODER_STACK 20480

typedef struct {
    uint16_t len;
    uint8_t data[PORTULA_SINK_FRAME];
} sink_slot_t;

static sink_slot_t s_slots[PORTULA_SINK_SLOTS];
static QueueHandle_t s_free_q;
static QueueHandle_t s_ready_q;
static volatile bool s_sink_live;
static uint32_t s_drops;

static TaskHandle_t s_dec_task;
static volatile bool s_dec_stop;
static esp_a2d_mcc_t s_dec_mcc;

static void sink_flush(void)
{
    uint8_t slot;
    if (s_free_q == NULL || s_ready_q == NULL) {
        return;
    }
    while (xQueueReceive(s_free_q, &slot, 0) == pdTRUE) {
    }
    while (xQueueReceive(s_ready_q, &slot, 0) == pdTRUE) {
    }
    for (slot = 0; slot < PORTULA_SINK_SLOTS; slot++) {
        xQueueSend(s_free_q, &slot, 0);
    }
}

static void sink_data_cb(esp_a2d_conn_hdl_t conn_hdl, esp_a2d_audio_buff_t *audio_buf)
{
    uint8_t slot;
    uint16_t n;
    (void)conn_hdl;
    if (audio_buf == NULL) {
        return;
    }
    if (!s_sink_live || s_free_q == NULL || audio_buf->data == NULL) {
        esp_a2d_audio_buff_free(audio_buf);
        return;
    }
    n = audio_buf->data_len;
    if (n == 0 || n > PORTULA_SINK_FRAME || xQueueReceive(s_free_q, &slot, 0) != pdTRUE) {
        s_drops++;
        if (s_drops == 1) {
            ESP_LOGW(TAG, "sink queue full");
        }
        esp_a2d_audio_buff_free(audio_buf);
        return;
    }
    memcpy(s_slots[slot].data, audio_buf->data, n);
    s_slots[slot].len = n;
    esp_a2d_audio_buff_free(audio_buf);
    if (xQueueSend(s_ready_q, &slot, 0) != pdTRUE) {
        xQueueSend(s_free_q, &slot, 0);
    }
}

bool portula_sink_bind(void)
{
    if (s_free_q == NULL) {
        s_free_q = xQueueCreate(PORTULA_SINK_SLOTS, sizeof(uint8_t));
    }
    if (s_ready_q == NULL) {
        s_ready_q = xQueueCreate(PORTULA_SINK_SLOTS, sizeof(uint8_t));
    }
    if (s_free_q == NULL || s_ready_q == NULL) {
        return false;
    }
    s_sink_live = false;
    sink_flush();
    s_drops = 0;
    if (esp_a2d_sink_register_audio_data_callback(sink_data_cb) != ESP_OK) {
        return false;
    }
    s_sink_live = true;
    return true;
}

void portula_sink_unbind(void)
{
    s_sink_live = false;
}

static void write_pcm(const uint8_t *pcm, uint32_t bytes, bool mono)
{
    if (pcm == NULL || bytes == 0 || s_dec_stop) {
        return;
    }
    if (!mono) {
        int frames = (int)(bytes / 4);
        if (frames <= 0) {
            return;
        }
        portula_bridge_note_pcm((const int16_t *)pcm, frames);
        portula_codec_write(pcm, (size_t)frames * 4);
        return;
    }
    const int16_t *in = (const int16_t *)pcm;
    int samples = (int)(bytes / 2);
    while (samples > 0 && !s_dec_stop) {
        int16_t stereo[64 * 2];
        int n = samples > 64 ? 64 : samples;
        for (int i = 0; i < n; i++) {
            stereo[i * 2] = in[i];
            stereo[i * 2 + 1] = in[i];
        }
        portula_bridge_note_pcm(stereo, n);
        portula_codec_write(stereo, (size_t)n * 4);
        in += n;
        samples -= n;
    }
}

static bool grow_out(uint8_t **buf, uint32_t *cap, uint32_t need)
{
    uint8_t *next;
    if (buf == NULL || cap == NULL || need <= *cap || need > 16384) {
        return false;
    }
    next = heap_caps_realloc(*buf, need, MALLOC_CAP_8BIT);
    if (next == NULL) {
        return false;
    }
    *buf = next;
    *cap = need;
    return true;
}

static void decoder_stop_task(esp_audio_dec_handle_t dec, uint8_t *out)
{
    if (dec != NULL) {
        esp_audio_dec_close(dec);
    }
    heap_caps_free(out);
    s_dec_task = NULL;
    vTaskDelete(NULL);
}

static void decoder_task(void *arg)
{
    const esp_a2d_mcc_t *mcc = &s_dec_mcc;
    bool aac = mcc->type == ESP_A2D_MCT_M24;
    const esp_a2d_cie_m24_t *m24 = &mcc->cie.m24_info;
    portula_aac_choice_t aac_choice;
    esp_audio_dec_handle_t dec = NULL;
    uint8_t *out = NULL;
    uint32_t out_cap = 8192;
    bool mono;
    uint32_t rate;
    int misses = 0;
    (void)arg;

    portula_aac_choose(&aac_choice, aac, m24->obj_type, m24->samp_freq1, m24->samp_freq2, m24->ch, m24->br1, m24->br2,
                       m24->br3);
    if (aac && !aac_choice.ok) {
        ESP_LOGE(TAG, "aac config refused");
        decoder_stop_task(NULL, NULL);
        return;
    }
    if (!aac && mcc->type != ESP_A2D_MCT_SBC) {
        ESP_LOGE(TAG, "codec refused");
        decoder_stop_task(NULL, NULL);
        return;
    }

    mono = aac && aac_choice.mono;
    rate = aac ? aac_choice.sample_hz : portula_a2dp_rate_from_mcc(mcc);
    if (!portula_rate_ok(rate)) {
        rate = 44100;
    }

    static bool registered;
    if (!registered) {
        esp_audio_err_t reg = esp_audio_dec_register_default();
        if (reg != ESP_AUDIO_ERR_OK && reg != ESP_AUDIO_ERR_ALREADY_EXIST) {
            ESP_LOGE(TAG, "decoder register %d", (int)reg);
            decoder_stop_task(NULL, NULL);
            return;
        }
        registered = true;
    }

    esp_aac_dec_cfg_t aac_cfg = {
        .sample_rate = (int32_t)rate,
        .channel = mono ? ESP_AUDIO_MONO : ESP_AUDIO_DUAL,
        .bits_per_sample = ESP_AUDIO_BIT16,
        .no_adts_header = true,
        .aac_plus_enable = false,
    };
    esp_sbc_dec_cfg_t sbc_cfg = {
        .sbc_mode = ESP_SBC_MODE_STD,
        .ch_num = ESP_AUDIO_DUAL,
        .enable_plc = false,
    };
    esp_audio_dec_cfg_t cfg = {
        .type = aac ? ESP_AUDIO_TYPE_AAC : ESP_AUDIO_TYPE_SBC,
        .cfg = aac ? (void *)&aac_cfg : (void *)&sbc_cfg,
        .cfg_sz = aac ? sizeof(aac_cfg) : sizeof(sbc_cfg),
    };
    if (esp_audio_dec_open(&cfg, &dec) != ESP_AUDIO_ERR_OK || dec == NULL) {
        ESP_LOGE(TAG, "%s decoder open failed", aac ? "aac" : "sbc");
        decoder_stop_task(NULL, NULL);
        return;
    }
    out = heap_caps_malloc(out_cap, MALLOC_CAP_8BIT);
    if (out == NULL) {
        ESP_LOGE(TAG, "pcm buffer failed");
        decoder_stop_task(dec, NULL);
        return;
    }
    ESP_LOGI(TAG, "%s play %lu Hz", aac ? "aac" : "sbc", (unsigned long)rate);

    while (!s_dec_stop) {
        uint8_t slot;
        int guard = 0;
        esp_audio_dec_in_raw_t raw;
        if (xQueueReceive(s_ready_q, &slot, pdMS_TO_TICKS(20)) != pdTRUE) {
            continue;
        }
        if (slot >= PORTULA_SINK_SLOTS) {
            continue;
        }
        raw.buffer = s_slots[slot].data;
        raw.len = s_slots[slot].len;
        raw.consumed = 0;
        raw.frame_recover = ESP_AUDIO_DEC_RECOVERY_NONE;
        while (raw.len > 0 && !s_dec_stop && guard < 16) {
            esp_audio_dec_out_frame_t frame = {
                .buffer = out,
                .len = out_cap,
            };
            esp_audio_err_t err;
            guard++;
            raw.consumed = 0;
            err = esp_audio_dec_process(dec, &raw, &frame);
            if (err == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
                if (!grow_out(&out, &out_cap, frame.needed_size)) {
                    break;
                }
                continue;
            }
            if (err != ESP_AUDIO_ERR_OK) {
                if (misses == 0) {
                    ESP_LOGW(TAG, "%s decode %d", aac ? "aac" : "sbc", (int)err);
                }
                misses++;
                break;
            }
            misses = 0;
            if (raw.consumed == 0 || raw.consumed > raw.len) {
                break;
            }
            raw.buffer += raw.consumed;
            raw.len -= raw.consumed;
            if (frame.decoded_size > 0) {
                write_pcm(frame.buffer, frame.decoded_size, mono);
            }
        }
        xQueueSend(s_free_q, &slot, pdMS_TO_TICKS(20));
    }

    decoder_stop_task(dec, out);
}

void portula_decoder_start(const esp_a2d_mcc_t *mcc)
{
    if (mcc == NULL || s_dec_task != NULL) {
        return;
    }
    s_dec_mcc = *mcc;
    s_dec_stop = false;
    if (xTaskCreatePinnedToCore(decoder_task, "dec", PORTULA_DECODER_STACK, NULL, 2, &s_dec_task, 1) != pdPASS) {
        s_dec_task = NULL;
        ESP_LOGE(TAG, "decoder task failed");
    }
}

bool portula_decoder_stop(void)
{
    bool stop;
    if (s_dec_task == NULL) {
        return true;
    }
    s_dec_stop = true;
    for (int i = 0; i < 50 && s_dec_task != NULL; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    stop = s_dec_stop;
    if (!portula_encoder_stop_result(s_dec_task != NULL, &stop)) {
        s_dec_stop = stop;
        ESP_LOGE(TAG, "decoder still running");
        return false;
    }
    s_dec_stop = stop;
    return true;
}
