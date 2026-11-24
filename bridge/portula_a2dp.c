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

#include "esp_a2dp_api.h"
#include "esp_audio_enc.h"
#include "esp_audio_enc_default.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_sbc_enc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "portula_codec.h"

static const char *TAG = "portula-bt";

static SemaphoreHandle_t s_prof;
static volatile int s_wait_ok;
static bool s_up;
static uint8_t s_expect[6];
static volatile uint16_t s_conn;
static volatile uint16_t s_mtu = 672;

static TaskHandle_t s_enc_task;
static volatile bool s_enc_stop;
static esp_a2d_mcc_t s_enc_mcc;

static bool addr_eq(const uint8_t *a, const uint8_t *b)
{
    return memcmp(a, b, 6) == 0;
}

static void copy_name(char *dst, const uint8_t *src, size_t len)
{
    size_t n = 0;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (n < 47 && n < len && src[n] != '\0') {
        uint8_t c = src[n];
        dst[n] = (c >= 32 && c <= 126) ? (char)c : '?';
        n++;
    }
    dst[n] = '\0';
}

static bool post_evt(const portula_bt_evt_t *evt)
{
    return portula_bridge_on_bt(evt);
}

static void gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param)
{
    portula_bt_evt_t evt;
    memset(&evt, 0, sizeof(evt));

    switch (event) {
    case ESP_BT_GAP_DISC_RES_EVT:
        evt.kind = PORTULA_BT_FOUND;
        memcpy(evt.addr, param->disc_res.bda, 6);
        for (int i = 0; i < param->disc_res.num_prop; i++) {
            esp_bt_gap_dev_prop_t *prop = &param->disc_res.prop[i];
            if (prop->type == ESP_BT_GAP_DEV_PROP_COD && prop->val != NULL) {
                evt.has_cod = true;
                evt.cod = *(uint32_t *)prop->val;
            } else if (prop->type == ESP_BT_GAP_DEV_PROP_RSSI && prop->val != NULL) {
                evt.rssi_known = true;
                evt.rssi = *(int8_t *)prop->val;
            } else if (prop->type == ESP_BT_GAP_DEV_PROP_BDNAME && prop->val != NULL) {
                copy_name(evt.name, prop->val, prop->len);
            } else if (prop->type == ESP_BT_GAP_DEV_PROP_EIR && prop->val != NULL) {
                uint8_t len = 0;
                uint8_t *name = esp_bt_gap_resolve_eir_data(prop->val, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
                if (name == NULL) {
                    name = esp_bt_gap_resolve_eir_data(prop->val, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
                }
                if (name != NULL && evt.name[0] == '\0') {
                    copy_name(evt.name, name, len);
                }
            }
        }
        post_evt(&evt);
        break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
            evt.kind = PORTULA_BT_DISC_DONE;
            post_evt(&evt);
        }
        break;
    case ESP_BT_GAP_READ_REMOTE_NAME_EVT:
        evt.kind = PORTULA_BT_NAME;
        memcpy(evt.addr, param->read_rmt_name.bda, 6);
        if (param->read_rmt_name.stat == ESP_BT_STATUS_SUCCESS) {
            copy_name(evt.name, param->read_rmt_name.rmt_name, strlen((const char *)param->read_rmt_name.rmt_name));
        }
        post_evt(&evt);
        break;
    case ESP_BT_GAP_PIN_REQ_EVT:
        esp_bt_gap_pin_reply(param->pin_req.bda, false, 0, NULL);
        break;
    case ESP_BT_GAP_CFM_REQ_EVT: {
        if (!addr_eq(param->cfm_req.bda, s_expect)) {
            esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, false);
            break;
        }
        evt.kind = PORTULA_BT_CFM;
        memcpy(evt.addr, param->cfm_req.bda, 6);
        evt.num_val = param->cfm_req.num_val;
        if (!post_evt(&evt)) {
            esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, false);
        }
        break;
    }
    case ESP_BT_GAP_KEY_REQ_EVT:
        esp_bt_gap_ssp_passkey_reply(param->key_req.bda, false, 0);
        break;
    default:
        break;
    }
}

static void a2d_cb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param)
{
    portula_bt_evt_t evt;
    memset(&evt, 0, sizeof(evt));

    switch (event) {
    case ESP_A2D_PROF_STATE_EVT:
        s_wait_ok = param->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS ? 1 : 0;
        if (s_prof != NULL) {
            xSemaphoreGive(s_prof);
        }
        break;
    case ESP_A2D_SEP_REG_STATE_EVT:
        if (param->a2d_sep_reg_stat.reg_state != ESP_A2D_SEP_REG_SUCCESS) {
            ESP_LOGE(TAG, "sbc sep register %d", (int)param->a2d_sep_reg_stat.reg_state);
            s_wait_ok = 0;
        } else {
            ESP_LOGI(TAG, "sbc sep registered");
            s_wait_ok = 1;
        }
        if (s_prof != NULL) {
            xSemaphoreGive(s_prof);
        }
        break;
    case ESP_A2D_CONNECTION_STATE_EVT:
        evt.kind = PORTULA_BT_CONN;
        evt.state = (uint8_t)param->conn_stat.state;
        evt.conn_hdl = param->conn_stat.conn_hdl;
        evt.mtu = param->conn_stat.audio_mtu;
        memcpy(evt.addr, param->conn_stat.remote_bda, 6);
        if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
            s_conn = 0;
        }
        post_evt(&evt);
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        evt.kind = PORTULA_BT_AUDIO;
        evt.state = (uint8_t)param->audio_stat.state;
        evt.conn_hdl = param->audio_stat.conn_hdl;
        memcpy(evt.addr, param->audio_stat.remote_bda, 6);
        post_evt(&evt);
        break;
    case ESP_A2D_AUDIO_CFG_EVT:
        evt.kind = PORTULA_BT_CFG;
        evt.conn_hdl = param->audio_cfg.conn_hdl;
        evt.mcc = param->audio_cfg.mcc;
        memcpy(evt.addr, param->audio_cfg.remote_bda, 6);
        post_evt(&evt);
        break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
        evt.kind = PORTULA_BT_MEDIA_ACK;
        evt.media_cmd = (uint8_t)param->media_ctrl_stat.cmd;
        evt.media_status = (uint8_t)param->media_ctrl_stat.status;
        post_evt(&evt);
        break;
    default:
        break;
    }
}

static bool wait_prof(void)
{
    if (xSemaphoreTake(s_prof, pdMS_TO_TICKS(3000)) != pdTRUE) {
        return false;
    }
    return s_wait_ok == 1;
}

bool portula_a2dp_start(void)
{
    if (s_up) {
        return true;
    }
    if (s_prof == NULL) {
        s_prof = xSemaphoreCreateBinary();
        if (s_prof == NULL) {
            return false;
        }
    }

    esp_err_t rel = esp_bt_controller_mem_release(ESP_BT_MODE_BLE);
    if (rel != ESP_OK && rel != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "ble pool release: %s", esp_err_to_name(rel));
    }

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    if (esp_bt_controller_init(&bt_cfg) != ESP_OK) {
        ESP_LOGE(TAG, "controller init failed");
        return false;
    }
    if (esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT) != ESP_OK) {
        ESP_LOGE(TAG, "controller enable failed");
        esp_bt_controller_deinit();
        return false;
    }

    esp_bluedroid_config_t host = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    if (esp_bluedroid_init_with_cfg(&host) != ESP_OK || esp_bluedroid_enable() != ESP_OK) {
        ESP_LOGE(TAG, "bluedroid init failed");
        esp_bt_controller_disable();
        esp_bt_controller_deinit();
        return false;
    }

    esp_bt_gap_register_callback(gap_cb);
    esp_bt_gap_set_device_name("Portula");
    esp_bt_io_cap_t cap = ESP_BT_IO_CAP_IO;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &cap, sizeof(cap));
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);

    esp_a2d_register_callback(a2d_cb);
    s_wait_ok = 0;
    xSemaphoreTake(s_prof, 0);
    if (esp_a2d_source_init() != ESP_OK || !wait_prof()) {
        ESP_LOGE(TAG, "a2dp source init failed");
        portula_a2dp_shutdown();
        return false;
    }

    esp_a2d_mcc_t mcc = {
        .type = ESP_A2D_MCT_SBC,
        .cie.sbc_info = {
            .samp_freq = ESP_A2D_SBC_CIE_SF_44K | ESP_A2D_SBC_CIE_SF_48K,
            .ch_mode = ESP_A2D_SBC_CIE_CH_MODE_STEREO | ESP_A2D_SBC_CIE_CH_MODE_JOINT_STEREO,
            .block_len = ESP_A2D_SBC_CIE_BLOCK_LEN_16 | ESP_A2D_SBC_CIE_BLOCK_LEN_12 |
                         ESP_A2D_SBC_CIE_BLOCK_LEN_8 | ESP_A2D_SBC_CIE_BLOCK_LEN_4,
            .num_subbands = ESP_A2D_SBC_CIE_NUM_SUBBANDS_8,
            .alloc_mthd = ESP_A2D_SBC_CIE_ALLOC_MTHD_LOUDNESS,
            .min_bitpool = 2,
            .max_bitpool = 35,
        },
    };
    s_wait_ok = 0;
    xSemaphoreTake(s_prof, 0);
    if (esp_a2d_source_register_stream_endpoint(0, &mcc) != ESP_OK || !wait_prof()) {
        ESP_LOGE(TAG, "sbc endpoint failed");
        portula_a2dp_shutdown();
        return false;
    }

    s_up = true;
    ESP_LOGI(TAG, "bluetooth up, free %lu, min %lu, largest %lu",
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return true;
}

void portula_a2dp_shutdown(void)
{
    portula_encoder_stop();
    s_conn = 0;
    s_up = false;
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) {
        if (s_prof != NULL) {
            xSemaphoreTake(s_prof, 0);
        }
        esp_a2d_source_deinit();
        if (s_prof != NULL) {
            xSemaphoreTake(s_prof, pdMS_TO_TICKS(2000));
        }
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) {
        esp_bt_controller_disable();
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_INITED) {
        esp_bt_controller_deinit();
    }
}

void portula_a2dp_connect(const uint8_t addr[6])
{
    esp_bd_addr_t remote;
    memcpy(s_expect, addr, 6);
    memcpy(remote, addr, 6);
    esp_bt_gap_cancel_discovery();
    esp_a2d_source_connect(remote);
}

void portula_a2dp_disconnect(const uint8_t addr[6])
{
    if (addr == NULL) {
        return;
    }
    esp_bd_addr_t remote;
    memcpy(remote, addr, 6);
    esp_a2d_source_disconnect(remote);
}

void portula_a2dp_media_check(void)
{
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
}

void portula_a2dp_media_start(void)
{
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
}

void portula_a2dp_confirm(const uint8_t addr[6], bool accept)
{
    if (addr == NULL) {
        return;
    }
    esp_bd_addr_t remote;
    memcpy(remote, addr, 6);
    esp_bt_gap_ssp_confirm_reply(remote, accept);
}

void portula_a2dp_set_conn(uint16_t conn_hdl, uint16_t mtu)
{
    s_conn = conn_hdl;
    if (mtu > 0) {
        s_mtu = mtu;
    }
}

void portula_a2dp_inquiry(void)
{
    esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 8, 0);
}

void portula_a2dp_read_name(const uint8_t addr[6])
{
    esp_bd_addr_t remote;
    memcpy(remote, addr, 6);
    esp_bt_gap_read_remote_name(remote);
}

uint32_t portula_a2dp_rate_from_mcc(const esp_a2d_mcc_t *mcc)
{
    if (mcc == NULL || mcc->type != ESP_A2D_MCT_SBC) {
        return 44100;
    }
    if ((mcc->cie.sbc_info.samp_freq & ESP_A2D_SBC_CIE_SF_48K) &&
        !(mcc->cie.sbc_info.samp_freq & ESP_A2D_SBC_CIE_SF_44K)) {
        return 48000;
    }
    return 44100;
}

static int pick_blocks(uint8_t mask)
{
    if (mask & ESP_A2D_SBC_CIE_BLOCK_LEN_16) {
        return 16;
    }
    if (mask & ESP_A2D_SBC_CIE_BLOCK_LEN_12) {
        return 12;
    }
    if (mask & ESP_A2D_SBC_CIE_BLOCK_LEN_8) {
        return 8;
    }
    return 4;
}

static void downmix(const int16_t *stereo, int16_t *mono, int frames)
{
    for (int i = 0; i < frames; i++) {
        int32_t sum = (int32_t)stereo[i * 2] + (int32_t)stereo[i * 2 + 1];
        mono[i] = (int16_t)(sum / 2);
    }
}

static void meter_and_maybe_mute(int16_t *stereo, int frames)
{
    portula_bridge_note_pcm(stereo, frames);
    if (!portula_codec_muted()) {
        return;
    }
    memset(stereo, 0, (size_t)frames * 2 * sizeof(int16_t));
}

static void send_frame(const uint8_t *data, uint16_t len, uint32_t *timestamp, int samples)
{
    uint16_t conn = s_conn;
    if (conn == 0 || len == 0 || len > s_mtu) {
        return;
    }
    esp_a2d_audio_buff_t *buf = esp_a2d_audio_buff_alloc(len);
    if (buf == NULL || buf->data == NULL) {
        if (buf != NULL) {
            esp_a2d_audio_buff_free(buf);
        }
        return;
    }
    memcpy(buf->data, data, len);
    buf->data_len = len;
    buf->number_frame = 1;
    buf->timestamp = *timestamp;
    esp_err_t err = esp_a2d_source_audio_data_send(conn, buf);
    if (err != ESP_OK) {
        esp_a2d_audio_buff_free(buf);
        vTaskDelay(pdMS_TO_TICKS(5));
        return;
    }
    *timestamp += (uint32_t)samples;
}

static void encoder_task(void *arg)
{
    (void)arg;
    const esp_a2d_mcc_t *mcc = &s_enc_mcc;
    const esp_a2d_cie_sbc_t *sbc_cie = &mcc->cie.sbc_info;
    int blocks = pick_blocks(sbc_cie->block_len);
    int subbands = (sbc_cie->num_subbands & ESP_A2D_SBC_CIE_NUM_SUBBANDS_4) &&
                           !(sbc_cie->num_subbands & ESP_A2D_SBC_CIE_NUM_SUBBANDS_8)
                       ? 4
                       : 8;
    int frames = blocks * subbands;
    int bitpool = sbc_cie->max_bitpool;
    if (bitpool < 2 || bitpool > 53) {
        bitpool = 35;
    }

    int ch_mode = ESP_SBC_CH_MODE_STEREO;
    bool mono = false;
    if (sbc_cie->ch_mode & ESP_A2D_SBC_CIE_CH_MODE_JOINT_STEREO) {
        ch_mode = ESP_SBC_CH_MODE_JOINT_STEREO;
    } else if (sbc_cie->ch_mode & ESP_A2D_SBC_CIE_CH_MODE_STEREO) {
        ch_mode = ESP_SBC_CH_MODE_STEREO;
    } else if (sbc_cie->ch_mode & ESP_A2D_SBC_CIE_CH_MODE_DUAL_CHANNEL) {
        ch_mode = ESP_SBC_CH_MODE_DUAL;
    } else {
        ch_mode = ESP_SBC_CH_MODE_MONO;
        mono = true;
    }
    int alloc = ESP_SBC_ALLOC_LOUDNESS;
    if ((sbc_cie->alloc_mthd & ESP_A2D_SBC_CIE_ALLOC_MTHD_SNR) &&
        !(sbc_cie->alloc_mthd & ESP_A2D_SBC_CIE_ALLOC_MTHD_LOUDNESS)) {
        alloc = ESP_SBC_ALLOC_SNR;
    }

    static bool registered;
    if (!registered) {
        esp_audio_enc_register_default();
        registered = true;
    }

    esp_sbc_enc_config_t sbc_cfg = {
        .sample_rate = (int)portula_a2dp_rate_from_mcc(mcc),
        .bits_per_sample = 16,
        .sbc_mode = ESP_SBC_MODE_STD,
        .allocation_method = alloc,
        .bitpool = bitpool,
        .block_length = blocks,
        .sub_bands_num = subbands,
        .ch_mode = ch_mode,
    };
    esp_audio_enc_config_t enc_cfg = {
        .type = ESP_AUDIO_TYPE_SBC,
        .cfg = &sbc_cfg,
        .cfg_sz = sizeof(sbc_cfg),
    };
    esp_audio_enc_handle_t enc = NULL;
    if (esp_audio_enc_open(&enc_cfg, &enc) != ESP_AUDIO_ERR_OK || enc == NULL) {
        ESP_LOGE(TAG, "sbc encoder open failed");
        s_enc_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    int in_size = 0;
    int out_size = 0;
    esp_audio_enc_get_frame_size(enc, &in_size, &out_size);
    if (in_size <= 0 || in_size > 1024 || out_size <= 0 || out_size > 512 || frames > 128) {
        ESP_LOGE(TAG, "sbc frame size %d/%d", in_size, out_size);
        esp_audio_enc_close(enc);
        s_enc_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    uint8_t pcm[1024];
    uint8_t coded[512];
    int16_t stereo[256];
    uint32_t timestamp = 0;
    bool paced = portula_codec_ready();
    while (!s_enc_stop) {
        memset(pcm, 0, (size_t)in_size);
        memset(stereo, 0, sizeof(stereo));
        if (paced && frames > 0) {
            size_t need = (size_t)frames * 2 * sizeof(int16_t);
            size_t got = 0;
            if (portula_codec_read(stereo, need, &got) != ESP_OK || got != need) {
                memset(stereo, 0, need);
            }
            meter_and_maybe_mute(stereo, frames);
            if (mono) {
                downmix(stereo, (int16_t *)pcm, frames);
            } else if ((int)need <= in_size) {
                memcpy(pcm, stereo, need);
            }
        } else if (frames > 0) {
            meter_and_maybe_mute(stereo, frames);
        }

        if (s_enc_stop) {
            break;
        }

        esp_audio_enc_in_frame_t in = {
            .buffer = pcm,
            .len = (uint32_t)in_size,
        };
        esp_audio_enc_out_frame_t out = {
            .buffer = coded,
            .len = (uint32_t)out_size,
        };
        if (esp_audio_enc_process(enc, &in, &out) == ESP_AUDIO_ERR_OK && out.encoded_bytes > 0) {
            send_frame(coded, (uint16_t)out.encoded_bytes, &timestamp, frames);
        }
        if (!paced) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    esp_audio_enc_close(enc);
    s_enc_task = NULL;
    vTaskDelete(NULL);
}

void portula_encoder_start(const esp_a2d_mcc_t *mcc)
{
    if (mcc == NULL || s_enc_task != NULL) {
        return;
    }
    s_enc_mcc = *mcc;
    s_enc_stop = false;
    if (xTaskCreatePinnedToCore(encoder_task, "sbc", 8192, NULL, 6, &s_enc_task, 0) != pdPASS) {
        s_enc_task = NULL;
        ESP_LOGE(TAG, "encoder task failed");
    }
}

bool portula_encoder_stop(void)
{
    if (s_enc_task == NULL) {
        return true;
    }
    s_enc_stop = true;
    for (int i = 0; i < 50 && s_enc_task != NULL; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (s_enc_task != NULL) {
        ESP_LOGE(TAG, "encoder still in a read");
        return false;
    }
    s_enc_stop = false;
    return true;
}

bool portula_encoder_running(void)
{
    return s_enc_task != NULL;
}
