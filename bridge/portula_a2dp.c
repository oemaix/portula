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
#include "esp_avrc_api.h"
#include "esp_aac_enc.h"
#include "esp_audio_enc.h"
#include "esp_audio_enc_default.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_sbc_enc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "portula_aac_heap_probe.h"
#include "portula_codec.h"

static const char *TAG = "portula-bt";

static SemaphoreHandle_t s_prof;
static volatile int s_wait_ok;
static bool s_up;
static bool s_sink;
static bool s_a2d;
static bool s_avrc;
static volatile bool s_peer_tg;
static uint8_t s_avrc_tl;
static uint8_t s_expect[6];
static volatile uint16_t s_conn;
static volatile uint16_t s_mtu = 672;

static TaskHandle_t s_enc_task;
static volatile bool s_enc_stop;
static volatile bool s_tx_restart;
static esp_a2d_mcc_t s_enc_mcc;

static void copy_name(char *dst, const uint8_t *src, size_t len)
{
    portula_copy_bt_name(dst, PORTULA_LABEL_LEN, src, len);
}

static void open_bt_trace(void)
{
    /* P-0068. The open failure reason is a debug line. */
    static const char *tags[] = {"BT_APPL", "BT_AVDT", "BT_BTM", "BT_L2CAP", "BT_SDP", "BT_BTC"};
    for (size_t i = 0; i < sizeof(tags) / sizeof(tags[0]); i++) {
        esp_log_level_set(tags[i], ESP_LOG_DEBUG);
    }
}

static bool addr_bonded(const uint8_t addr[6])
{
    int num = esp_bt_gap_get_bond_device_num();
    if (num <= 0) {
        return false;
    }
    if (num > 16) {
        num = 16;
    }
    esp_bd_addr_t list[16];
    int n = num;
    if (esp_bt_gap_get_bond_device_list(&n, list) != ESP_OK) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (memcmp(list[i], addr, 6) == 0) {
            return true;
        }
    }
    return false;
}

static const char *a2d_state_name(esp_a2d_connection_state_t state)
{
    switch (state) {
    case ESP_A2D_CONNECTION_STATE_DISCONNECTED:
        return "down";
    case ESP_A2D_CONNECTION_STATE_CONNECTING:
        return "opening";
    case ESP_A2D_CONNECTION_STATE_CONNECTED:
        return "up";
    case ESP_A2D_CONNECTION_STATE_DISCONNECTING:
        return "closing";
    default:
        return "other";
    }
}

static void log_sbc_cie(const char *what, const esp_a2d_cie_sbc_t *sbc)
{
    ESP_LOGI(TAG, "%s sbc sf %u ch %u blk %u sub %u alloc %u pool %u-%u", what, sbc->samp_freq, sbc->ch_mode,
             sbc->block_len, sbc->num_subbands, sbc->alloc_mthd, sbc->min_bitpool, sbc->max_bitpool);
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
        esp_bt_gap_pin_reply(param->pin_req.bda, portula_accept_legacy_pin(), 0, NULL);
        break;
    case ESP_BT_GAP_CFM_REQ_EVT: {
        /* The activated row is the accept. A headset has no digit key (P-0066). */
        const uint8_t *bda = param->cfm_req.bda;
        ESP_LOGI(TAG, "ssp confirm %02x:%02x:%02x:%02x:%02x:%02x %06lu", bda[0], bda[1], bda[2], bda[3], bda[4], bda[5],
                 (unsigned long)param->cfm_req.num_val);
        bool selected = portula_cfm_for_selected(bda, s_expect);
        if (!selected) {
            ESP_LOGW(TAG, "ssp confirm rejected, not the selected peer");
        }
        esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, selected);
        break;
    }
    case ESP_BT_GAP_KEY_REQ_EVT:
        esp_bt_gap_ssp_passkey_reply(param->key_req.bda, portula_accept_passkey(), 0);
        break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
        ESP_LOGI(TAG, "auth %02x:%02x:%02x:%02x:%02x:%02x stat %d key %d", param->auth_cmpl.bda[0],
                 param->auth_cmpl.bda[1], param->auth_cmpl.bda[2], param->auth_cmpl.bda[3], param->auth_cmpl.bda[4],
                 param->auth_cmpl.bda[5], (int)param->auth_cmpl.stat, (int)param->auth_cmpl.lk_type);
        break;
    case ESP_BT_GAP_ENC_CHG_EVT:
        ESP_LOGI(TAG, "encrypt mode %d", (int)param->enc_chg.enc_mode);
        break;
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT:
        ESP_LOGI(TAG, "acl up hdl %u stat %d", (unsigned)param->acl_conn_cmpl_stat.handle,
                 (int)param->acl_conn_cmpl_stat.stat);
        break;
    case ESP_BT_GAP_ACL_DISCONN_CMPL_STAT_EVT:
        ESP_LOGW(TAG, "acl down hdl %u reason %u", (unsigned)param->acl_disconn_cmpl_stat.handle,
                 (unsigned)param->acl_disconn_cmpl_stat.reason);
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
        s_wait_ok = portula_a2d_init_ok((int)param->a2d_prof_stat.init_state) ? 1 : 0;
        if (s_prof != NULL) {
            xSemaphoreGive(s_prof);
        }
        break;
    case ESP_A2D_SEP_REG_STATE_EVT:
        if (!portula_sep_reg_ok((int)param->a2d_sep_reg_stat.reg_state)) {
            ESP_LOGE(TAG, "sep %u register %d", (unsigned)param->a2d_sep_reg_stat.seid,
                     (int)param->a2d_sep_reg_stat.reg_state);
            s_wait_ok = 0;
        } else {
            ESP_LOGI(TAG, "sep %u registered", (unsigned)param->a2d_sep_reg_stat.seid);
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
            ESP_LOGW(TAG, "a2dp %s rsn %u", a2d_state_name(param->conn_stat.state),
                     (unsigned)param->conn_stat.disc_rsn);
        } else {
            ESP_LOGI(TAG, "a2dp %s", a2d_state_name(param->conn_stat.state));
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
    case ESP_A2D_REPORT_SNK_CODEC_CAPS_EVT:
        if (param->a2d_report_snk_codec_caps_stat.mcc.type == ESP_A2D_MCT_SBC) {
            log_sbc_cie("sink cap", &param->a2d_report_snk_codec_caps_stat.mcc.cie.sbc_info);
        } else if (param->a2d_report_snk_codec_caps_stat.mcc.type == ESP_A2D_MCT_M24) {
            const esp_a2d_cie_m24_t *m24 = &param->a2d_report_snk_codec_caps_stat.mcc.cie.m24_info;
            ESP_LOGI(TAG, "sink cap aac obj %02x sf %02x/%02x ch %02x", m24->obj_type, m24->samp_freq1, m24->samp_freq2,
                     m24->ch);
        } else {
            ESP_LOGI(TAG, "sink cap type %u", (unsigned)param->a2d_report_snk_codec_caps_stat.mcc.type);
        }
        break;
    case ESP_A2D_REPORT_SNK_ALL_CODEC_CAPS_EVT: {
        uint8_t n = param->a2d_report_snk_all_codec_caps_stat.sep_num;
        esp_a2d_sep_mcc_t *seps = param->a2d_report_snk_all_codec_caps_stat.sep_mcc;
        ESP_LOGI(TAG, "sink seps %u", (unsigned)n);
        if (seps == NULL) {
            break;
        }
        for (uint8_t i = 0; i < n; i++) {
            if (seps[i].mcc.type == ESP_A2D_MCT_SBC) {
                log_sbc_cie("sink sep", &seps[i].mcc.cie.sbc_info);
            } else if (seps[i].mcc.type == ESP_A2D_MCT_M24) {
                const esp_a2d_cie_m24_t *m24 = &seps[i].mcc.cie.m24_info;
                ESP_LOGI(TAG, "sink sep seid %u aac obj %02x sf %02x/%02x ch %02x", seps[i].seid, m24->obj_type,
                         m24->samp_freq1, m24->samp_freq2, m24->ch);
            } else {
                ESP_LOGI(TAG, "sink sep seid %u type %u", seps[i].seid, (unsigned)seps[i].mcc.type);
            }
        }
        break;
    }
    case ESP_A2D_REPORT_SNK_DELAY_VALUE_EVT:
        ESP_LOGI(TAG, "sink delay %u", (unsigned)param->a2d_report_delay_value_stat.delay_value);
        break;
    default:
        ESP_LOGI(TAG, "a2dp event %d", (int)event);
        break;
    }
}

static void avrc_ct_cb(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *param)
{
    esp_err_t err;
    if (param == NULL) {
        return;
    }
    if (event == ESP_AVRC_CT_CONNECTION_STATE_EVT) {
        /* The stack reports this connection only when the peer is a target. */
        s_peer_tg = param->conn_stat.connected;
        ESP_LOGI(TAG, "avrcp ct %s", s_peer_tg ? "up" : "down");
        return;
    }
    if (event != ESP_AVRC_CT_PASSTHROUGH_RSP_EVT || !s_up || !s_avrc) {
        return;
    }
    if (param->psth_rsp.key_state != ESP_AVRC_PT_CMD_STATE_PRESSED) {
        return;
    }
    if (param->psth_rsp.rsp_code != ESP_AVRC_RSP_ACCEPT) {
        ESP_LOGW(TAG, "avrcp press rsp %u", (unsigned)param->psth_rsp.rsp_code);
    }
    err = esp_avrc_ct_send_passthrough_cmd(param->psth_rsp.tl, param->psth_rsp.key_code,
                                           ESP_AVRC_PT_CMD_STATE_RELEASED);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "avrcp release failed");
    }
}

static void avrc_tg_cb(esp_avrc_tg_cb_event_t event, esp_avrc_tg_cb_param_t *param)
{
    if (event == ESP_AVRC_TG_CONNECTION_STATE_EVT && param != NULL) {
        ESP_LOGI(TAG, "avrcp tg %s", param->conn_stat.connected ? "up" : "down");
    }
}

static void avrc_stop(void)
{
    if (!s_avrc) {
        return;
    }
    s_avrc = false;
    s_peer_tg = false;
    esp_avrc_tg_deinit();
    esp_avrc_ct_deinit();
}

static bool wait_prof(void)
{
    if (xSemaphoreTake(s_prof, pdMS_TO_TICKS(3000)) != pdTRUE) {
        return false;
    }
    return s_wait_ok == 1;
}

static bool register_sep(uint8_t seid, const esp_a2d_mcc_t *mcc)
{
    esp_err_t err;
    s_wait_ok = 0;
    xSemaphoreTake(s_prof, 0);
    if (s_sink) {
        err = esp_a2d_sink_register_stream_endpoint(seid, mcc);
    } else {
        err = esp_a2d_source_register_stream_endpoint(seid, mcc);
    }
    return err == ESP_OK && wait_prof();
}

static bool register_aac(const portula_aac_caps_t *aac)
{
    esp_a2d_mcc_t mcc = {
        .type = ESP_A2D_MCT_M24,
        .cie.m24_info = {
            .drc = aac->drc,
            .obj_type = aac->obj_type,
            .samp_freq1 = aac->samp_freq1,
            .ch = aac->ch,
            .samp_freq2 = aac->samp_freq2,
            .br1 = aac->br1,
            .vbr = aac->vbr,
            .br2 = aac->br2,
            .br3 = aac->br3,
        },
    };
    if (register_sep(aac->seid, &mcc)) {
        return true;
    }
    ESP_LOGW(TAG, "aac endpoint %u failed", (unsigned)aac->seid);
    return false;
}

bool portula_a2dp_start(bool sink)
{
    if (s_up) {
        return s_sink == sink;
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
    open_bt_trace();

    esp_bt_gap_register_callback(gap_cb);
    esp_bt_gap_set_device_name("Portula");
    esp_bt_io_cap_t cap = ESP_BT_IO_CAP_IO;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &cap, sizeof(cap));
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);

    esp_avrc_ct_register_callback(avrc_ct_cb);
    esp_avrc_tg_register_callback(avrc_tg_cb);
    s_avrc = true;
    if (esp_avrc_ct_init() != ESP_OK || esp_avrc_tg_init() != ESP_OK) {
        ESP_LOGE(TAG, "avrcp init failed");
        portula_a2dp_shutdown();
        return false;
    }

    esp_a2d_register_callback(a2d_cb);
    s_sink = sink;
    s_wait_ok = 0;
    xSemaphoreTake(s_prof, 0);
    if (sink) {
        if (!portula_sink_bind() || esp_a2d_sink_init() != ESP_OK) {
            ESP_LOGE(TAG, "a2dp sink init failed");
            portula_a2dp_shutdown();
            return false;
        }
    } else if (esp_a2d_source_init() != ESP_OK) {
        ESP_LOGE(TAG, "a2dp source init failed");
        portula_a2dp_shutdown();
        return false;
    }
    s_a2d = true;
    if (!wait_prof()) {
        ESP_LOGE(TAG, "a2dp %s init failed", sink ? "sink" : "source");
        portula_a2dp_shutdown();
        return false;
    }

    /* One rate per SEP. The stack keeps 44.1 kHz when that rate is in the same mask (P-0086). */
    portula_aac_caps_t aac;
    int aac_n = 0;
    portula_aac_local_caps(&aac, 0, false);
    if (register_aac(&aac)) {
        aac_n = 1;
        portula_aac_local_caps(&aac, 1, true);
        if (register_aac(&aac)) {
            aac_n = 2;
        }
    } else {
        portula_aac_local_caps(&aac, 0, true);
        if (register_aac(&aac)) {
            aac_n = 1;
        }
    }

    portula_sbc_caps_t caps;
    portula_sbc_local_caps(&caps);
    caps.seid = portula_sbc_seid(aac_n);
    esp_a2d_mcc_t mcc = {
        .type = ESP_A2D_MCT_SBC,
        .cie.sbc_info = {
            .samp_freq = caps.samp_freq,
            .ch_mode = caps.ch_mode,
            .block_len = caps.block_len,
            .num_subbands = caps.num_subbands,
            .alloc_mthd = caps.alloc_mthd,
            .min_bitpool = caps.min_bitpool,
            .max_bitpool = caps.max_bitpool,
        },
    };
    if (!register_sep(caps.seid, &mcc)) {
        ESP_LOGE(TAG, "sbc endpoint failed");
        portula_a2dp_shutdown();
        return false;
    }

    s_up = true;
    ESP_LOGI(TAG, "bluetooth %s up, free %lu, min %lu, largest %lu", sink ? "sink" : "source",
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    if (!sink) {
        portula_aac_heap_probe_arm();
    }
    return true;
}

void portula_a2dp_shutdown(void)
{
    portula_encoder_stop();
    portula_decoder_stop();
    portula_sink_unbind();
    s_conn = 0;
    s_up = false;
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) {
        if (s_prof != NULL) {
            xSemaphoreTake(s_prof, 0);
        }
        avrc_stop();
        if (s_a2d) {
            if (s_sink) {
                esp_a2d_sink_deinit();
            } else {
                esp_a2d_source_deinit();
            }
            s_a2d = false;
        }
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
    ESP_LOGI(TAG, "connect %02x:%02x:%02x:%02x:%02x:%02x bonded %d", addr[0], addr[1], addr[2], addr[3], addr[4],
             addr[5], addr_bonded(addr) ? 1 : 0);
    esp_bt_gap_cancel_discovery();
    if (s_sink) {
        esp_a2d_sink_connect(remote);
    } else {
        esp_a2d_source_connect(remote);
    }
}

void portula_a2dp_unbond(const uint8_t addr[6])
{
    if (!s_up || addr == NULL) {
        return;
    }
    esp_bd_addr_t bda;
    memcpy(bda, addr, 6);
    if (esp_bt_gap_remove_bond_device(bda) != ESP_OK) {
        ESP_LOGW(TAG, "unbond failed");
    }
}

void portula_a2dp_unbond_all(void)
{
    if (!s_up) {
        return;
    }
    int num = esp_bt_gap_get_bond_device_num();
    if (num <= 0) {
        return;
    }
    if (num > 16) {
        num = 16;
    }
    esp_bd_addr_t list[16];
    int n = num;
    if (esp_bt_gap_get_bond_device_list(&n, list) != ESP_OK) {
        return;
    }
    for (int i = 0; i < n; i++) {
        esp_bt_gap_remove_bond_device(list[i]);
    }
}

void portula_a2dp_disconnect(const uint8_t addr[6])
{
    if (addr == NULL) {
        return;
    }
    esp_bd_addr_t remote;
    memcpy(remote, addr, 6);
    if (s_sink) {
        esp_a2d_sink_disconnect(remote);
    } else {
        esp_a2d_source_disconnect(remote);
    }
}

void portula_a2dp_media_check(void)
{
    if (s_sink) {
        return;
    }
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
}

void portula_a2dp_media_start(void)
{
    if (s_sink) {
        return;
    }
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
}

void portula_a2dp_media_suspend(void)
{
    if (s_sink) {
        return;
    }
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
}

void portula_a2dp_toggle_play(bool play)
{
    uint8_t key = play ? ESP_AVRC_PT_CMD_PLAY : ESP_AVRC_PT_CMD_PAUSE;
    uint8_t tl;
    esp_err_t err;
    if (!s_up || !s_avrc) {
        return;
    }
    if (!s_peer_tg) {
        ESP_LOGW(TAG, "avrcp target missing");
        return;
    }
    tl = s_avrc_tl & 0x0F;
    s_avrc_tl++;
    err = esp_avrc_ct_send_passthrough_cmd(tl, key, ESP_AVRC_PT_CMD_STATE_PRESSED);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "avrcp %s failed", play ? "play" : "pause");
        return;
    }
    ESP_LOGI(TAG, "avrcp %s", play ? "play" : "pause");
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
    if (mcc == NULL) {
        return portula_rate_from_sbc(false, 0);
    }
    if (mcc->type == ESP_A2D_MCT_M24) {
        const esp_a2d_cie_m24_t *m24 = &mcc->cie.m24_info;
        portula_aac_choice_t choice;
        portula_aac_choose(&choice, true, m24->obj_type, m24->samp_freq1, m24->samp_freq2, m24->ch, m24->br1, m24->br2,
                           m24->br3);
        return choice.ok ? choice.sample_hz : 44100;
    }
    return portula_rate_from_sbc(mcc->type == ESP_A2D_MCT_SBC, mcc->cie.sbc_info.samp_freq);
}

static void meter_and_maybe_mute(int16_t *stereo, int frames)
{
    portula_bridge_note_pcm(stereo, frames);
    if (portula_codec_muted()) {
        portula_zero_pcm(stereo, frames);
    }
}

static void note_miss(int *misses, bool *restart_asked, const char *why)
{
    (*misses)++;
    if (*misses >= 64 && !*restart_asked) {
        *restart_asked = true;
        s_tx_restart = true;
        ESP_LOGW(TAG, "%s", why);
        portula_a2dp_media_suspend();
    }
}

static bool send_frame(const uint8_t *data, uint16_t len, uint32_t *timestamp, int samples, uint16_t limit)
{
    uint16_t conn = s_conn;
    if (conn == 0 || len == 0 || len > limit || len > s_mtu) {
        return false;
    }
    esp_a2d_audio_buff_t *buf = esp_a2d_audio_buff_alloc(len);
    if (buf == NULL || buf->data == NULL) {
        if (buf != NULL) {
            esp_a2d_audio_buff_free(buf);
        }
        return false;
    }
    memcpy(buf->data, data, len);
    buf->data_len = len;
    buf->number_frame = 1;
    buf->timestamp = *timestamp;
    esp_err_t err = esp_a2d_source_audio_data_send(conn, buf);
    if (err != ESP_OK) {
        esp_a2d_audio_buff_free(buf);
        return false;
    }
    *timestamp += (uint32_t)samples;
    return true;
}

/* One SBC frame is 2.9 ms. A one-tick wait is shorter than that and the
 * tx queue fills until L2CAP stops pulling (P-0074). */
static void hold_frame(int64_t t0, int64_t frame_us)
{
    int64_t left = frame_us - (esp_timer_get_time() - t0);
    if (left >= 2000) {
        vTaskDelay(pdMS_TO_TICKS((uint32_t)((left - 1000) / 1000)));
        left = frame_us - (esp_timer_get_time() - t0);
    }
    if (left > 50) {
        esp_rom_delay_us((uint32_t)left);
    }
}

static void encoder_stop_task(esp_audio_enc_handle_t enc, uint8_t *heap_pcm, uint8_t *heap_coded, int16_t *heap_stereo)
{
    if (enc != NULL) {
        esp_audio_enc_close(enc);
    }
    heap_caps_free(heap_pcm);
    heap_caps_free(heap_coded);
    heap_caps_free(heap_stereo);
    s_enc_task = NULL;
    vTaskDelete(NULL);
}

static void encoder_pump(esp_audio_enc_handle_t enc, uint8_t *pcm, uint8_t *coded, int16_t *stereo, size_t stereo_bytes,
                         int in_size, int out_size, int frames, bool mono, bool aac, int64_t frame_us, uint8_t *heap_pcm,
                         uint8_t *heap_coded, int16_t *heap_stereo)
{
    uint32_t timestamp = 0;
    bool paced = portula_codec_ready();
    int misses = 0;
    bool restart_asked = false;
    int pcm_peak = 0;
    int pcm_left = 100;
    if (paced) {
        portula_codec_drain();
    }
    while (!s_enc_stop) {
        int64_t t0 = esp_timer_get_time();
        if (restart_asked) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        memset(pcm, 0, (size_t)in_size);
        memset(stereo, 0, stereo_bytes);
        if (paced && frames > 0) {
            size_t need = (size_t)frames * 2 * sizeof(int16_t);
            size_t got = 0;
            esp_err_t rd = portula_codec_read(stereo, need, &got);
            if (got > need) {
                got = need;
            }
            got -= got % (2 * sizeof(int16_t));
            if (rd != ESP_OK || got < need) {
                memset((uint8_t *)stereo + got, 0, need - got);
            }
            if (pcm_left > 0) {
                for (int i = 0; i < frames * 2; i++) {
                    int v = stereo[i] < 0 ? -stereo[i] : stereo[i];
                    if (v > pcm_peak) {
                        pcm_peak = v;
                    }
                }
                pcm_left--;
                if (pcm_left == 0) {
                    ESP_LOGI(TAG, "pcm peak %d", pcm_peak);
                }
            }
            meter_and_maybe_mute(stereo, frames);
            if (mono) {
                portula_downmix(stereo, (int16_t *)pcm, frames);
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
        esp_audio_err_t enc_ret = esp_audio_enc_process(enc, &in, &out);
        if (enc_ret == ESP_AUDIO_ERR_OK && out.encoded_bytes > 0) {
            uint16_t limit = aac ? portula_aac_tx_limit(s_mtu) : s_mtu;
            if ((uint32_t)out.encoded_bytes > limit) {
                if (misses == 0) {
                    ESP_LOGW(TAG, "%s frame %u over mtu %u", aac ? "aac" : "sbc", (unsigned)out.encoded_bytes,
                             (unsigned)limit);
                }
                if (paced) {
                    note_miss(&misses, &restart_asked, "frame over mtu, suspend stream");
                }
            } else if (send_frame(coded, (uint16_t)out.encoded_bytes, &timestamp, frames, limit)) {
                misses = 0;
            } else if (paced) {
                note_miss(&misses, &restart_asked, "send failed, suspend stream");
            }
        } else {
            if (misses == 0) {
                ESP_LOGW(TAG, "%s encode failed %d", aac ? "aac" : "sbc", (int)enc_ret);
            }
            if (paced) {
                note_miss(&misses, &restart_asked, "encode failed, suspend stream");
            }
        }
        if (paced) {
            hold_frame(t0, frame_us);
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    encoder_stop_task(enc, heap_pcm, heap_coded, heap_stereo);
}

/* The SBC frame buffers stay in this frame so the AAC path does not carry them (P-0087). */
__attribute__((noinline)) static void encoder_pump_sbc(esp_audio_enc_handle_t enc, int in_size, int out_size, int frames,
                                                       bool mono, int64_t frame_us)
{
    uint8_t pcm[1024];
    uint8_t coded[512];
    int16_t stereo[256];
    encoder_pump(enc, pcm, coded, stereo, sizeof(stereo), in_size, out_size, frames, mono, false, frame_us, NULL, NULL,
                 NULL);
}

static void encoder_task(void *arg)
{
    (void)arg;
    const esp_a2d_mcc_t *mcc = &s_enc_mcc;
    bool aac = mcc->type == ESP_A2D_MCT_M24;
    const esp_a2d_cie_sbc_t *sbc_cie = &mcc->cie.sbc_info;
    const esp_a2d_cie_m24_t *m24 = &mcc->cie.m24_info;
    portula_sbc_choice_t choice;
    portula_aac_choice_t aac_choice;
    portula_sbc_choose(&choice, mcc->type == ESP_A2D_MCT_SBC, sbc_cie->samp_freq, sbc_cie->ch_mode,
                       sbc_cie->block_len, sbc_cie->num_subbands, sbc_cie->alloc_mthd, sbc_cie->max_bitpool);
    portula_aac_choose(&aac_choice, aac, m24->obj_type, m24->samp_freq1, m24->samp_freq2, m24->ch, m24->br1, m24->br2,
                       m24->br3);
    int blocks = choice.blocks;
    int subbands = choice.subbands;
    int frames = aac ? aac_choice.frames : choice.frames;
    int bitpool = portula_sbc_air_bitpool(sbc_cie->min_bitpool, choice.bitpool);
    int ch_mode = ESP_SBC_CH_MODE_STEREO;
    if (choice.channel == PORTULA_SBC_MODE_JOINT) {
        ch_mode = ESP_SBC_CH_MODE_JOINT_STEREO;
    } else if (choice.channel == PORTULA_SBC_MODE_STEREO) {
        ch_mode = ESP_SBC_CH_MODE_STEREO;
    } else if (choice.channel == PORTULA_SBC_MODE_DUAL) {
        ch_mode = ESP_SBC_CH_MODE_DUAL;
    } else {
        ch_mode = ESP_SBC_CH_MODE_MONO;
    }
    bool mono = aac ? aac_choice.mono : choice.mono;
    int alloc = choice.alloc == PORTULA_SBC_SNR ? ESP_SBC_ALLOC_SNR : ESP_SBC_ALLOC_LOUDNESS;
    uint32_t rate = aac ? aac_choice.sample_hz : (choice.sample_hz != 0 ? choice.sample_hz : 44100);

    static bool registered;
    if (!registered) {
        esp_audio_enc_register_default();
        registered = true;
    }

    esp_sbc_enc_config_t sbc_cfg = {
        .sample_rate = (int)rate,
        .bits_per_sample = 16,
        .sbc_mode = ESP_SBC_MODE_STD,
        .allocation_method = alloc,
        .bitpool = bitpool,
        .block_length = blocks,
        .sub_bands_num = subbands,
        .ch_mode = ch_mode,
    };
    esp_aac_enc_config_t aac_cfg = {
        .sample_rate = (int)rate,
        .channel = mono ? ESP_AUDIO_MONO : ESP_AUDIO_DUAL,
        .bits_per_sample = ESP_AUDIO_BIT16,
        .bitrate = aac_choice.bitrate,
        .adts_used = false,
    };
    esp_audio_enc_config_t enc_cfg = {
        .type = aac ? ESP_AUDIO_TYPE_AAC : ESP_AUDIO_TYPE_SBC,
        .cfg = aac ? (void *)&aac_cfg : (void *)&sbc_cfg,
        .cfg_sz = aac ? sizeof(aac_cfg) : sizeof(sbc_cfg),
    };
    esp_audio_enc_handle_t enc = NULL;
    uint8_t *heap_pcm = NULL;
    uint8_t *heap_coded = NULL;
    int16_t *heap_stereo = NULL;
    if (aac && !aac_choice.ok) {
        ESP_LOGE(TAG, "aac config refused");
        encoder_stop_task(NULL, NULL, NULL, NULL);
        return;
    }
    if (esp_audio_enc_open(&enc_cfg, &enc) != ESP_AUDIO_ERR_OK || enc == NULL) {
        ESP_LOGE(TAG, "%s encoder open failed", aac ? "aac" : "sbc");
        encoder_stop_task(NULL, NULL, NULL, NULL);
        return;
    }

    int in_size = 0;
    int out_size = 0;
    esp_audio_enc_get_frame_size(enc, &in_size, &out_size);
    if (aac) {
        int sample_ch = mono ? 1 : 2;
        if (in_size <= 0 || out_size <= 0 || in_size > 8192 || out_size > 4096 || (in_size % (sample_ch * 2)) != 0) {
            ESP_LOGE(TAG, "aac frame size %d/%d", in_size, out_size);
            encoder_stop_task(enc, NULL, NULL, NULL);
            return;
        }
        frames = in_size / (sample_ch * 2);
    } else if (in_size <= 0 || in_size > 1024 || out_size <= 0 || out_size > 512 || frames > 128) {
        ESP_LOGE(TAG, "sbc frame size %d/%d", in_size, out_size);
        encoder_stop_task(enc, NULL, NULL, NULL);
        return;
    }

    int64_t frame_us = aac ? 23220 : 2902;
    if (frames > 0 && rate > 0) {
        frame_us = ((int64_t)frames * 1000000LL) / (int64_t)rate;
    }
    if (frame_us < 1000) {
        frame_us = 1000;
    }
    if (aac) {
        size_t stereo_bytes = (size_t)frames * 2 * sizeof(int16_t);
        ESP_LOGI(TAG, "aac air %lu Hz bitrate %d", (unsigned long)rate, aac_choice.bitrate);
        heap_pcm = heap_caps_calloc((size_t)in_size, 1, MALLOC_CAP_8BIT);
        heap_coded = heap_caps_malloc((size_t)out_size, MALLOC_CAP_8BIT);
        heap_stereo = heap_caps_calloc(stereo_bytes, 1, MALLOC_CAP_8BIT);
        if (heap_pcm == NULL || heap_coded == NULL || heap_stereo == NULL) {
            ESP_LOGE(TAG, "aac frame mem lack");
            encoder_stop_task(enc, heap_pcm, heap_coded, heap_stereo);
            return;
        }
        encoder_pump(enc, heap_pcm, heap_coded, heap_stereo, stereo_bytes, in_size, out_size, frames, mono, true,
                     frame_us, heap_pcm, heap_coded, heap_stereo);
        return;
    }

    ESP_LOGI(TAG, "sbc air %lu Hz bitpool %d of %d blocks %d sub %d",
             (unsigned long)rate, bitpool, choice.bitpool, blocks, subbands);
    /* Probe build only. One AAC open on this task, then close (D-0031). */
    portula_aac_heap_probe();
    encoder_pump_sbc(enc, in_size, out_size, frames, mono, frame_us);
}

void portula_encoder_start(const esp_a2d_mcc_t *mcc)
{
    if (mcc == NULL || s_enc_task != NULL) {
        return;
    }
    s_enc_mcc = *mcc;
    s_enc_stop = false;
    /* CPU 1, below the panel (priority 3) and the buttons (priority 4).
     * CPU 0 stays with the Bluetooth task so idle can run (P-0073). */
    if (xTaskCreatePinnedToCore(encoder_task, "enc", 8192, NULL, 2, &s_enc_task, 1) != pdPASS) {
        s_enc_task = NULL;
        ESP_LOGE(TAG, "encoder task failed");
    }
}

bool portula_encoder_stop(void)
{
    bool stop;
    if (s_enc_task == NULL) {
        return true;
    }
    s_enc_stop = true;
    for (int i = 0; i < 50 && s_enc_task != NULL; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    stop = s_enc_stop;
    if (!portula_encoder_stop_result(s_enc_task != NULL, &stop)) {
        s_enc_stop = stop;
        ESP_LOGE(TAG, "encoder still in a read");
        return false;
    }
    s_enc_stop = stop;
    return true;
}

bool portula_encoder_running(void)
{
    return s_enc_task != NULL;
}

bool portula_encoder_take_restart(void)
{
    bool restart = s_tx_restart;
    s_tx_restart = false;
    return restart;
}
