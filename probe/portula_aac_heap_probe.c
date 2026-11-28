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
 * One AAC open on the Core Basic while the SBC encoder is already open (D-0031).
 * The product build leaves the switch off, so these calls return.
 * A log line is not a passed session (P-0004). This pass does not register
 * an AAC endpoint (P-0006, P-0069).
 */

#include "portula_aac_heap_probe.h"

#include "sdkconfig.h"

#if defined(CONFIG_PORTULA_AAC_HEAP_PROBE)

#include "esp_aac_enc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "aac-heap";

enum {
    PORTULA_AAC_RATE = 44100,
    PORTULA_AAC_BITRATE = 128000,
    PORTULA_AAC_IN_MAX = 8192,
    PORTULA_AAC_OUT_MAX = 4096,
};

static bool s_armed;
static bool s_ran;

static void log_mark(const char *step)
{
    ESP_LOGI(TAG, "%s free %lu min %lu largest %lu", step,
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void portula_aac_heap_probe_arm(void)
{
    if (s_armed) {
        return;
    }
    s_armed = true;
    log_mark("armed");
}

void portula_aac_heap_probe(void)
{
    esp_aac_enc_config_t cfg = {
        .sample_rate = PORTULA_AAC_RATE,
        .channel = ESP_AUDIO_DUAL,
        .bits_per_sample = ESP_AUDIO_BIT16,
        .bitrate = PORTULA_AAC_BITRATE,
        .adts_used = false,
    };
    void *enc = NULL;
    int in_size = 0;
    int out_size = 0;
    uint8_t *pcm = NULL;
    uint8_t *coded = NULL;
    esp_audio_err_t err;

    if (s_ran) {
        return;
    }
    s_ran = true;

    log_mark("before");
    err = esp_aac_enc_open(&cfg, sizeof(cfg), &enc);
    if (err != ESP_AUDIO_ERR_OK || enc == NULL) {
        ESP_LOGI(TAG, "open failed %d free %lu min %lu largest %lu", (int)err,
                 (unsigned long)esp_get_free_heap_size(),
                 (unsigned long)esp_get_minimum_free_heap_size(),
                 (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        if (enc != NULL) {
            esp_aac_enc_close(enc);
        }
        log_mark("closed");
        return;
    }

    esp_aac_enc_get_frame_size(enc, &in_size, &out_size);
    ESP_LOGI(TAG, "open ok free %lu min %lu largest %lu in %d out %d",
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), in_size, out_size);
    if (in_size <= 0 || out_size <= 0 || in_size > PORTULA_AAC_IN_MAX || out_size > PORTULA_AAC_OUT_MAX) {
        ESP_LOGI(TAG, "frame size %d/%d", in_size, out_size);
        esp_aac_enc_close(enc);
        log_mark("closed");
        return;
    }

    pcm = heap_caps_calloc((size_t)in_size, 1, MALLOC_CAP_8BIT);
    coded = heap_caps_malloc((size_t)out_size, MALLOC_CAP_8BIT);
    if (pcm == NULL || coded == NULL) {
        log_mark("frame mem lack");
    } else {
        esp_audio_enc_in_frame_t in = {
            .buffer = pcm,
            .len = (uint32_t)in_size,
        };
        esp_audio_enc_out_frame_t out = {
            .buffer = coded,
            .len = (uint32_t)out_size,
        };
        err = esp_aac_enc_process(enc, &in, &out);
        if (err == ESP_AUDIO_ERR_OK) {
            ESP_LOGI(TAG, "frame ok free %lu min %lu largest %lu bytes %lu",
                     (unsigned long)esp_get_free_heap_size(),
                     (unsigned long)esp_get_minimum_free_heap_size(),
                     (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                     (unsigned long)out.encoded_bytes);
        } else {
            ESP_LOGI(TAG, "frame failed %d free %lu min %lu largest %lu", (int)err,
                     (unsigned long)esp_get_free_heap_size(),
                     (unsigned long)esp_get_minimum_free_heap_size(),
                     (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        }
    }

    heap_caps_free(pcm);
    heap_caps_free(coded);
    esp_aac_enc_close(enc);
    log_mark("closed");
}

#else

void portula_aac_heap_probe_arm(void)
{
}

void portula_aac_heap_probe(void)
{
}

#endif
