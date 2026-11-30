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

#include "portula_bridge.h"

#include <string.h>

#include "esp_a2dp_api.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "portula_a2dp.h"
#include "portula_codec.h"

static const char *TAG = "portula-bridge";

#define MSG_MODE 1
#define MSG_CONNECT 2
#define MSG_DISCONNECT 3
#define MSG_INQUIRY 4
#define MSG_LEVEL 5
#define MSG_MUTE 6
#define MSG_BACKLIGHT 7
#define MSG_BT 8
#define MSG_PAIR 9
#define MSG_FORGET 10
#define MSG_CLEAR 11
#define MSG_PLAY 12

typedef struct {
    uint8_t kind;
    uint8_t mode;
    int8_t level_delta;
    portula_bt_evt_t bt;
} bridge_msg_t;

static SemaphoreHandle_t s_mu;
static QueueHandle_t s_q;
static QueueHandle_t s_found;
static portula_snapshot_t s_snap;
static uint8_t s_bl = PORTULA_BACKLIGHT_60S;
static uint8_t s_last[6];
static uint8_t s_jlast[6];
static uint8_t s_wanted[6];
static uint8_t s_line_level = 4;
static uint8_t s_jack_level = 4;
static bool s_jack;
static portula_peer_store_t s_peers;
static bool s_radio;
static bool s_audio;
static int s_tx_restarts;
static bool s_cfg;
static uint16_t s_hdl;
static esp_a2d_mcc_t s_mcc;
static portula_media_t s_media;
static portula_cfm_t s_cfm;

static bool addr_eq(const uint8_t *a, const uint8_t *b)
{
    return portula_addr_eq(a, b);
}

static bool addr_zero(const uint8_t *a)
{
    return portula_addr_zero(a);
}

static void copy_label(char *dst, const char *src)
{
    portula_copy_label(dst, PORTULA_LABEL_LEN, src);
}

/* Held only around snapshot and peer writes. Do not hold it across encoder_stop. */
static void snap_lock(void)
{
    if (s_mu != NULL) {
        xSemaphoreTake(s_mu, portMAX_DELAY);
    }
}

static void snap_unlock(void)
{
    if (s_mu != NULL) {
        xSemaphoreGive(s_mu);
    }
}

static void format_addr(char *dst, const uint8_t *addr)
{
    portula_format_addr(dst, PORTULA_LABEL_LEN, addr);
}

static const char *peer_name(const uint8_t *addr)
{
    return portula_peer_name(&s_peers, addr);
}

static void remember(const uint8_t *addr, const char *name, int8_t rssi, bool rssi_known)
{
    snap_lock();
    if (portula_peer_remember(&s_peers, addr, name, rssi, rssi_known) != 0) {
        s_snap.peer_gen++;
    }
    snap_unlock();
}

static const char *idle_label(void)
{
    return s_jack ? "No phone" : "No sink";
}

static uint8_t *role_last(void)
{
    return s_jack ? s_jlast : s_last;
}

static void nvs_store(void)
{
    nvs_handle_t nvs;
    if (s_jack) {
        s_jack_level = s_snap.level_step;
    } else {
        s_line_level = s_snap.level_step;
    }
    if (nvs_open("portula", NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    nvs_set_u8(nvs, "mode", (uint8_t)s_snap.mode);
    nvs_set_u8(nvs, "level", s_line_level);
    nvs_set_u8(nvs, "jlevel", s_jack_level);
    nvs_set_u8(nvs, "mute", s_snap.muted ? 1 : 0);
    nvs_set_u8(nvs, "bl", s_bl);
    nvs_set_blob(nvs, "last", s_last, sizeof(s_last));
    nvs_set_blob(nvs, "jlast", s_jlast, sizeof(s_jlast));
    nvs_set_blob(nvs, "peers", &s_peers, sizeof(s_peers));
    nvs_commit(nvs);
    nvs_close(nvs);
}

static void nvs_load(void)
{
    s_snap.mode = PORTULA_MODE_LINE_BT;
    s_snap.level_step = 4;
    s_snap.level_max = portula_codec_gain_max();
    s_bl = PORTULA_BACKLIGHT_60S;
    s_snap.backlight = s_bl;
    copy_label(s_snap.label, "No sink");
    s_snap.sample_hz = 44100;
    s_snap.codec = PORTULA_CODEC_SBC;
    s_snap.jack = PORTULA_JACK_UNKNOWN;
    s_snap.battery_known = false;

    nvs_handle_t nvs;
    if (nvs_open("portula", NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    uint8_t value = 0;
    if (nvs_get_u8(nvs, "mode", &value) == ESP_OK && value == PORTULA_MODE_BT_JACK) {
        s_snap.mode = PORTULA_MODE_BT_JACK;
        copy_label(s_snap.label, "No phone");
    }
    if (nvs_get_u8(nvs, "level", &value) == ESP_OK && value <= portula_codec_gain_max()) {
        s_line_level = value;
    }
    if (nvs_get_u8(nvs, "jlevel", &value) == ESP_OK && value <= portula_codec_gain_max()) {
        s_jack_level = value;
    }
    s_snap.level_step = s_snap.mode == PORTULA_MODE_BT_JACK ? s_jack_level : s_line_level;
    if (nvs_get_u8(nvs, "mute", &value) == ESP_OK) {
        s_snap.muted = value != 0;
    }
    if (nvs_get_u8(nvs, "bl", &value) == ESP_OK && value <= PORTULA_BACKLIGHT_ALWAYS) {
        s_bl = value;
        s_snap.backlight = s_bl;
    }
    size_t len = sizeof(s_last);
    nvs_get_blob(nvs, "last", s_last, &len);
    len = sizeof(s_jlast);
    if (nvs_get_blob(nvs, "jlast", s_jlast, &len) != ESP_OK || len != sizeof(s_jlast)) {
        memset(s_jlast, 0, sizeof(s_jlast));
    }
    len = sizeof(s_peers);
    if (nvs_get_blob(nvs, "peers", &s_peers, &len) != ESP_OK || len != sizeof(s_peers) ||
        s_peers.count > PORTULA_PEER_MAX) {
        memset(&s_peers, 0, sizeof(s_peers));
    }
    nvs_close(nvs);
}

static void post(const bridge_msg_t *msg)
{
    if (s_q == NULL || xQueueSend(s_q, msg, pdMS_TO_TICKS(50)) != pdTRUE) {
        ESP_LOGW(TAG, "queue full");
    }
}

static void media_cancel(void)
{
    portula_media_cancel(&s_media);
}

static void media_kick(void)
{
    if (portula_media_kick(&s_media, s_hdl != 0, s_audio) == PORTULA_MEDIA_CHECK) {
        portula_a2dp_media_check();
    }
}

static void media_poll(void)
{
    if (portula_media_poll(&s_media, s_hdl != 0, s_audio, esp_timer_get_time()) == PORTULA_MEDIA_CHECK) {
        portula_a2dp_media_check();
    }
}

static void pairing_finish(bool reply, bool accept)
{
    uint8_t addr[6];
    bool pending = s_cfm.pending;
    memcpy(addr, s_cfm.addr, 6);
    portula_cfm_clear(&s_cfm);
    if (pending && reply) {
        portula_a2dp_confirm(addr, accept);
    }
    snap_lock();
    s_snap.pairing = false;
    s_snap.pairing_code = 0;
    snap_unlock();
}

static bool stop_mode(void)
{
    s_audio = false;
    s_cfg = false;
    media_cancel();
    pairing_finish(true, false);
    portula_encoder_take_restart();
    if (!portula_encoder_stop() || !portula_decoder_stop()) {
        ESP_LOGE(TAG, "audio task still running, mode left up");
        return false;
    }
    if (s_radio) {
        portula_a2dp_shutdown();
        s_radio = false;
    }
    portula_codec_close();
    s_hdl = 0;
    portula_a2dp_set_conn(0, 0);
    snap_lock();
    s_snap.link = PORTULA_LINK_DOWN;
    s_snap.discovering = false;
    s_snap.level_known = false;
    copy_label(s_snap.label, idle_label());
    memset(s_snap.meter, 0, sizeof(s_snap.meter));
    s_snap.clip = false;
    snap_unlock();
    return true;
}

static void show_peer(const uint8_t *addr)
{
    char label[PORTULA_LABEL_LEN];
    snap_lock();
    const char *name = peer_name(addr);
    if (name != NULL) {
        copy_label(label, name);
    } else {
        format_addr(label, addr);
    }
    copy_label(s_snap.label, label);
    snap_unlock();
}

static void start_mode(portula_mode_t mode)
{
    uint8_t level;
    bool muted;
    bool jack = mode == PORTULA_MODE_BT_JACK;
    uint8_t *last;
    if (mode != PORTULA_MODE_LINE_BT && mode != PORTULA_MODE_BT_JACK) {
        return;
    }
    if (s_snap.mode == PORTULA_MODE_BT_JACK) {
        s_jack_level = s_snap.level_step;
    } else {
        s_line_level = s_snap.level_step;
    }
    if (!stop_mode()) {
        return;
    }
    s_jack = jack;
    level = jack ? s_jack_level : s_line_level;
    snap_lock();
    s_snap.mode = mode;
    s_snap.level_step = level;
    s_snap.sample_hz = 44100;
    s_snap.codec = PORTULA_CODEC_SBC;
    copy_label(s_snap.label, idle_label());
    muted = s_snap.muted;
    snap_unlock();
    nvs_store();

    if (jack ? portula_codec_play(level, false) : portula_codec_open(level, muted)) {
        snap_lock();
        s_snap.level_known = true;
        s_snap.level_max = portula_codec_gain_max();
        snap_unlock();
    } else {
        snap_lock();
        s_snap.level_known = false;
        snap_unlock();
        ESP_LOGW(TAG, "%s is not running", jack ? "headphone output" : "line input");
    }

    if (!portula_a2dp_start(jack)) {
        snap_lock();
        s_snap.link = PORTULA_LINK_DOWN;
        snap_unlock();
        return;
    }
    s_radio = true;
    last = role_last();
    if (!addr_zero(last)) {
        memcpy(s_wanted, last, 6);
        show_peer(last);
        snap_lock();
        s_snap.link = PORTULA_LINK_WAIT;
        snap_unlock();
        portula_a2dp_connect(last);
    }
}

static bool known_peer(const uint8_t *addr)
{
    return portula_peer_known(&s_peers, addr);
}

static void accept_conn(const portula_bt_evt_t *evt)
{
    if (!portula_accept_wanted(evt->addr, s_wanted)) {
        portula_a2dp_disconnect(evt->addr);
        return;
    }
    s_hdl = evt->conn_hdl;
    s_tx_restarts = 0;
    portula_a2dp_set_conn(evt->conn_hdl, evt->mtu);
    memcpy(role_last(), evt->addr, 6);
    remember(evt->addr, NULL, 0, false);
    show_peer(evt->addr);
    snap_lock();
    s_snap.link = PORTULA_LINK_WAIT;
    snap_unlock();
    nvs_store();
    if (!s_jack) {
        media_cancel();
        media_kick();
    }
}

static void on_bt(const portula_bt_evt_t *evt)
{
    switch (evt->kind) {
    case PORTULA_BT_CONN:
        if (evt->state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
            accept_conn(evt);
        } else if (evt->state == ESP_A2D_CONNECTION_STATE_CONNECTING) {
            snap_lock();
            s_snap.link = PORTULA_LINK_WAIT;
            snap_unlock();
        } else if (evt->state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
            s_audio = false;
            s_cfg = false;
            media_cancel();
            pairing_finish(true, false);
            portula_encoder_take_restart();
            portula_encoder_stop();
            portula_decoder_stop();
            s_hdl = 0;
            portula_a2dp_set_conn(0, 0);
            snap_lock();
            s_snap.link = PORTULA_LINK_DOWN;
            s_snap.codec = PORTULA_CODEC_SBC;
            copy_label(s_snap.label, idle_label());
            memset(s_snap.meter, 0, sizeof(s_snap.meter));
            s_snap.clip = false;
            snap_unlock();
        }
        break;
    case PORTULA_BT_AUDIO:
        if (evt->state == ESP_A2D_AUDIO_STATE_STARTED) {
            s_audio = true;
            snap_lock();
            s_snap.link = PORTULA_LINK_UP;
            snap_unlock();
            if (s_cfg) {
                if (s_jack) {
                    portula_decoder_start(&s_mcc);
                } else {
                    portula_encoder_start(&s_mcc);
                }
            }
        } else {
            s_audio = false;
            bool restart = portula_encoder_take_restart();
            portula_encoder_stop();
            portula_decoder_stop();
            if (s_hdl != 0) {
                snap_lock();
                s_snap.link = PORTULA_LINK_WAIT;
                snap_unlock();
                if (!s_jack && restart && s_tx_restarts < 3) {
                    s_tx_restarts++;
                    ESP_LOGW(TAG, "restart a2dp stream");
                    media_kick();
                }
            }
        }
        break;
    case PORTULA_BT_CFG: {
        uint8_t codec = PORTULA_CODEC_SBC;
        if (evt->mcc.type == ESP_A2D_MCT_M24) {
            const esp_a2d_cie_m24_t *m24 = &evt->mcc.cie.m24_info;
            portula_aac_choice_t aac;
            portula_aac_choose(&aac, true, m24->obj_type, m24->samp_freq1, m24->samp_freq2, m24->ch, m24->br1, m24->br2,
                               m24->br3);
            if (!aac.ok) {
                ESP_LOGW(TAG, "refusing aac config");
                break;
            }
            codec = PORTULA_CODEC_AAC;
            ESP_LOGI(TAG, "aac cfg %lu Hz bitrate %d", (unsigned long)aac.sample_hz, aac.bitrate);
        } else if (evt->mcc.type != ESP_A2D_MCT_SBC) {
            ESP_LOGW(TAG, "refusing codec %u", (unsigned)evt->mcc.type);
            break;
        }
        s_mcc = evt->mcc;
        s_cfg = true;
        {
            uint32_t hz = portula_a2dp_rate_from_mcc(&s_mcc);
            snap_lock();
            bool change = hz != s_snap.sample_hz || codec != s_snap.codec;
            snap_unlock();
            if (change && portula_encoder_running() && !portula_encoder_stop()) {
                ESP_LOGE(TAG, "keeping the i2s rate, encoder still running");
                break;
            }
            if (change && !portula_decoder_stop()) {
                ESP_LOGE(TAG, "keeping the i2s rate, decoder still running");
                break;
            }
            portula_codec_set_rate(hz);
            snap_lock();
            s_snap.sample_hz = hz;
            s_snap.codec = codec;
            snap_unlock();
            if (s_audio) {
                if (s_jack) {
                    portula_decoder_start(&s_mcc);
                } else {
                    portula_encoder_start(&s_mcc);
                }
            }
        }
        break;
    }
    case PORTULA_BT_FOUND:
        if (!portula_inquiry_keep_role(evt->has_cod, evt->cod, known_peer(evt->addr), s_jack)) {
            break;
        }
        remember(evt->addr, evt->name, evt->rssi, evt->rssi_known);
        if (evt->name[0] == '\0') {
            portula_a2dp_read_name(evt->addr);
        }
        break;
    case PORTULA_BT_NAME:
        if (evt->name[0] != '\0') {
            remember(evt->addr, evt->name, 0, false);
            if (addr_eq(evt->addr, role_last()) && s_snap.link != PORTULA_LINK_DOWN) {
                show_peer(evt->addr);
            }
        }
        break;
    case PORTULA_BT_DISC_DONE:
        snap_lock();
        s_snap.discovering = false;
        snap_unlock();
        nvs_store();
        break;
    case PORTULA_BT_MEDIA_ACK: {
        if (evt->media_cmd == ESP_A2D_MEDIA_CTRL_SUSPEND) {
            break;
        }
        portula_media_step_t step = portula_media_on_ack(&s_media, s_hdl != 0, s_audio, evt->media_cmd, evt->media_status, esp_timer_get_time());
        if (step == PORTULA_MEDIA_START) {
            portula_a2dp_media_start();
        } else if (step == PORTULA_MEDIA_EXHAUSTED) {
            ESP_LOGW(TAG, "a2dp media start failed");
        }
        break;
    }
    case PORTULA_BT_CFM: {
        uint8_t rejected[6];
        if (portula_cfm_replace(&s_cfm, evt->addr, evt->num_val, rejected)) {
            portula_a2dp_confirm(rejected, false);
        }
        snap_lock();
        s_snap.pairing = true;
        s_snap.pairing_code = s_cfm.code;
        snap_unlock();
        break;
    }
    default:
        break;
    }
}

static void drop_link(const uint8_t *addr)
{
    s_audio = false;
    media_cancel();
    pairing_finish(true, false);
    portula_encoder_take_restart();
    portula_encoder_stop();
    portula_decoder_stop();
    portula_a2dp_disconnect(addr);
    s_hdl = 0;
    portula_a2dp_set_conn(0, 0);
    snap_lock();
    s_snap.link = PORTULA_LINK_DOWN;
    copy_label(s_snap.label, idle_label());
    memset(s_snap.meter, 0, sizeof(s_snap.meter));
    s_snap.clip = false;
    snap_unlock();
}

static void forget_addr(const uint8_t *addr)
{
    if (addr == NULL || addr_zero(addr)) {
        return;
    }
    if (addr_eq(addr, s_wanted) || (s_hdl != 0 && (addr_eq(addr, s_last) || addr_eq(addr, s_jlast)))) {
        drop_link(addr);
    }
    if (addr_eq(addr, s_wanted)) {
        memset(s_wanted, 0, sizeof(s_wanted));
    }
    if (addr_eq(addr, s_last)) {
        memset(s_last, 0, sizeof(s_last));
    }
    if (addr_eq(addr, s_jlast)) {
        memset(s_jlast, 0, sizeof(s_jlast));
    }
    snap_lock();
    if (portula_peer_forget(&s_peers, addr)) {
        s_snap.peer_gen++;
    }
    snap_unlock();
    portula_a2dp_unbond(addr);
    nvs_store();
}

static void clear_devices(void)
{
    uint8_t addr[6];
    memcpy(addr, s_wanted, 6);
    if (addr_zero(addr)) {
        memcpy(addr, role_last(), 6);
    }
    if (!addr_zero(addr)) {
        drop_link(addr);
    }
    memset(s_wanted, 0, sizeof(s_wanted));
    memset(s_last, 0, sizeof(s_last));
    memset(s_jlast, 0, sizeof(s_jlast));
    snap_lock();
    portula_peer_clear(&s_peers);
    s_snap.peer_gen++;
    s_snap.link = PORTULA_LINK_DOWN;
    copy_label(s_snap.label, idle_label());
    memset(s_snap.meter, 0, sizeof(s_snap.meter));
    s_snap.clip = false;
    snap_unlock();
    portula_a2dp_unbond_all();
    nvs_store();
}

static void handle(const bridge_msg_t *msg)
{
    switch (msg->kind) {
    case MSG_MODE:
        if (msg->mode == PORTULA_MODE_LINE_BT || msg->mode == PORTULA_MODE_BT_JACK) {
            start_mode((portula_mode_t)msg->mode);
        }
        break;
    case MSG_CONNECT:
        if (!s_radio || addr_zero(msg->bt.addr)) {
            break;
        }
        memcpy(s_wanted, msg->bt.addr, 6);
        show_peer(msg->bt.addr);
        snap_lock();
        s_snap.link = PORTULA_LINK_WAIT;
        snap_unlock();
        portula_a2dp_connect(msg->bt.addr);
        break;
    case MSG_DISCONNECT:
        s_audio = false;
        media_cancel();
        pairing_finish(true, false);
        portula_encoder_take_restart();
        portula_encoder_stop();
        portula_decoder_stop();
        portula_a2dp_disconnect(s_wanted);
        break;
    case MSG_PLAY:
        if (!s_jack || !s_radio) {
            break;
        }
        portula_a2dp_toggle_play(!s_audio);
        break;
    case MSG_INQUIRY:
        if (!s_radio) {
            break;
        }
        snap_lock();
        s_snap.discovering = true;
        snap_unlock();
        portula_a2dp_inquiry();
        break;
    case MSG_LEVEL:
        {
            snap_lock();
            if (!s_snap.level_known || s_snap.level_max == 0) {
                snap_unlock();
                break;
            }
            int cur = (int)s_snap.level_step;
            int step = portula_step_level(cur, msg->level_delta, (int)s_snap.level_max);
            if (step == cur) {
                snap_unlock();
                break;
            }
            s_snap.level_step = (uint8_t)step;
            snap_unlock();
            portula_codec_set_gain((uint8_t)step);
            nvs_store();
        }
        break;
    case MSG_MUTE:
        snap_lock();
        s_snap.muted = !s_snap.muted;
        {
            bool muted = s_snap.muted;
            snap_unlock();
            portula_codec_set_mute(muted);
        }
        nvs_store();
        break;
    case MSG_BACKLIGHT:
        snap_lock();
        s_bl = portula_cycle_backlight(s_bl);
        s_snap.backlight = s_bl;
        snap_unlock();
        nvs_store();
        break;
    case MSG_PAIR:
        pairing_finish(true, msg->mode != 0);
        break;
    case MSG_FORGET:
        forget_addr(msg->bt.addr);
        break;
    case MSG_CLEAR:
        clear_devices();
        break;
    case MSG_BT:
        on_bt(&msg->bt);
        break;
    default:
        break;
    }
}

static void bridge_task(void *arg)
{
    (void)arg;
    bridge_msg_t msg;
    while (true) {
        if (xQueueReceive(s_q, &msg, pdMS_TO_TICKS(50)) == pdTRUE) {
            handle(&msg);
        }
        if (s_found != NULL) {
            while (xQueueReceive(s_found, &msg, 0) == pdTRUE) {
                handle(&msg);
            }
        }
        media_poll();
    }
}

bool portula_bridge_on_bt(const portula_bt_evt_t *evt)
{
    if (evt == NULL) {
        return false;
    }
    QueueHandle_t queue = portula_bt_uses_discovery_queue(evt->kind) ? s_found : s_q;
    if (queue == NULL) {
        return false;
    }
    bridge_msg_t msg = {
        .kind = MSG_BT,
        .bt = *evt,
    };
    if (xQueueSend(queue, &msg, 0) == pdTRUE) {
        return true;
    }
    if (portula_bt_drop_is_reported(evt->kind)) {
        ESP_LOGW(TAG, "dropped bluetooth event %u", evt->kind);
    }
    return false;
}

void portula_bridge_note_pcm(const int16_t *stereo, int frames)
{
    (void)stereo;
    (void)frames;
}

void portula_bridge_init(void)
{
    s_mu = xSemaphoreCreateMutex();
    s_q = xQueueCreate(PORTULA_CTRL_QUEUE_LEN, sizeof(bridge_msg_t));
    s_found = xQueueCreate(PORTULA_FOUND_QUEUE_LEN, sizeof(bridge_msg_t));
    nvs_load();
    if (s_mu == NULL || s_q == NULL || s_found == NULL) {
        ESP_LOGE(TAG, "bridge queue failed");
        return;
    }
    if (xTaskCreatePinnedToCore(bridge_task, "bridge", 6144, NULL, 4, NULL, 0) != pdPASS) {
        ESP_LOGE(TAG, "bridge task failed");
        return;
    }
    bridge_msg_t msg = {
        .kind = MSG_MODE,
        .mode = (uint8_t)s_snap.mode,
    };
    post(&msg);
}

void portula_bridge_copy_snapshot(portula_snapshot_t *out)
{
    if (out == NULL || s_mu == NULL) {
        return;
    }
    snap_lock();
    *out = s_snap;
    snap_unlock();
}

int portula_bridge_copy_peers(portula_peer_view_t *out, int max)
{
    if (s_mu == NULL) {
        return 0;
    }
    snap_lock();
    int stored = s_peers.count;
    if (out == NULL || max <= 0) {
        snap_unlock();
        return stored;
    }
    int n = stored;
    if (n > max) {
        n = max;
    }
    for (int i = 0; i < n; i++) {
        memcpy(out[i].addr, s_peers.item[i].addr, 6);
        copy_label(out[i].name, s_peers.item[i].name);
        out[i].rssi = s_peers.item[i].rssi;
        out[i].rssi_known = s_peers.item[i].rssi_known;
        out[i].connected = s_snap.link != PORTULA_LINK_DOWN && addr_eq(s_peers.item[i].addr, role_last());
    }
    snap_unlock();
    return n;
}

uint8_t portula_bridge_backlight(void)
{
    if (s_mu == NULL) {
        return PORTULA_BACKLIGHT_60S;
    }
    snap_lock();
    uint8_t value = s_bl;
    snap_unlock();
    return value;
}

void portula_bridge_select_mode(portula_mode_t mode)
{
    bridge_msg_t msg = {.kind = MSG_MODE, .mode = (uint8_t)mode};
    post(&msg);
}

void portula_bridge_connect(const uint8_t addr[6])
{
    bridge_msg_t msg = {.kind = MSG_CONNECT};
    memcpy(msg.bt.addr, addr, 6);
    post(&msg);
}

void portula_bridge_disconnect(void)
{
    bridge_msg_t msg = {.kind = MSG_DISCONNECT};
    post(&msg);
}

void portula_bridge_inquiry(void)
{
    bridge_msg_t msg = {.kind = MSG_INQUIRY};
    post(&msg);
}

void portula_bridge_level_step(int delta)
{
    bridge_msg_t msg = {.kind = MSG_LEVEL, .level_delta = (int8_t)delta};
    post(&msg);
}

void portula_bridge_mute_toggle(void)
{
    bridge_msg_t msg = {.kind = MSG_MUTE};
    post(&msg);
}

void portula_bridge_play_toggle(void)
{
    bridge_msg_t msg = {.kind = MSG_PLAY};
    post(&msg);
}

void portula_bridge_cycle_backlight(void)
{
    bridge_msg_t msg = {.kind = MSG_BACKLIGHT};
    post(&msg);
}

void portula_bridge_pairing_reply(bool accept)
{
    bridge_msg_t msg = {.kind = MSG_PAIR, .mode = accept ? 1 : 0};
    post(&msg);
}

void portula_bridge_forget(const uint8_t addr[6])
{
    if (addr == NULL) {
        return;
    }
    bridge_msg_t msg = {.kind = MSG_FORGET};
    memcpy(msg.bt.addr, addr, 6);
    post(&msg);
}

void portula_bridge_clear_devices(void)
{
    bridge_msg_t msg = {.kind = MSG_CLEAR};
    post(&msg);
}
