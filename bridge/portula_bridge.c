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

#include <stdio.h>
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

#define MEDIA_RETRY_MAX 40
#define MEDIA_RETRY_US 200000

typedef struct {
    uint8_t addr[6];
    char name[PORTULA_LABEL_LEN];
    int8_t rssi;
    bool rssi_known;
} peer_t;

typedef struct {
    uint8_t count;
    peer_t item[PORTULA_PEER_MAX];
} peer_store_t;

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
static uint8_t s_wanted[6];
static peer_store_t s_peers;
static bool s_radio;
static bool s_audio;
static bool s_cfg;
static uint16_t s_hdl;
static esp_a2d_mcc_t s_mcc;
static int64_t s_meter_us;
static int64_t s_media_due;
static uint8_t s_media_tries;
static bool s_media_busy;
static bool s_cfm_pending;
static uint8_t s_cfm_addr[6];

static bool addr_eq(const uint8_t *a, const uint8_t *b)
{
    return memcmp(a, b, 6) == 0;
}

static bool addr_zero(const uint8_t *a)
{
    static const uint8_t zero[6];
    return memcmp(a, zero, 6) == 0;
}

static void copy_label(char *dst, const char *src)
{
    size_t i = 0;
    if (src == NULL) {
        src = "";
    }
    while (i < PORTULA_LABEL_LEN - 1 && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

/* Held only around snapshot and peer writes. The encoder task takes the same
 * mutex in portula_bridge_note_pcm, so do not hold it across encoder_stop. */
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
    snprintf(dst, PORTULA_LABEL_LEN, "%02x:%02x:%02x:%02x:%02x:%02x",
             addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
}

static const char *peer_name(const uint8_t *addr)
{
    for (uint8_t i = 0; i < s_peers.count; i++) {
        if (addr_eq(s_peers.item[i].addr, addr) && s_peers.item[i].name[0] != '\0') {
            return s_peers.item[i].name;
        }
    }
    return NULL;
}

static void remember(const uint8_t *addr, const char *name, int8_t rssi, bool rssi_known)
{
    snap_lock();
    for (uint8_t i = 0; i < s_peers.count; i++) {
        if (!addr_eq(s_peers.item[i].addr, addr)) {
            continue;
        }
        if (name != NULL && name[0] != '\0') {
            copy_label(s_peers.item[i].name, name);
        }
        if (rssi_known) {
            s_peers.item[i].rssi = rssi;
            s_peers.item[i].rssi_known = true;
        }
        s_snap.peer_gen++;
        snap_unlock();
        return;
    }
    if (s_peers.count >= PORTULA_PEER_MAX) {
        snap_unlock();
        return;
    }
    peer_t *slot = &s_peers.item[s_peers.count++];
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->addr, addr, 6);
    if (name != NULL && name[0] != '\0') {
        copy_label(slot->name, name);
    } else {
        format_addr(slot->name, addr);
    }
    slot->rssi = rssi;
    slot->rssi_known = rssi_known;
    s_snap.peer_gen++;
    snap_unlock();
}

static void nvs_store(void)
{
    nvs_handle_t nvs;
    if (nvs_open("portula", NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    nvs_set_u8(nvs, "mode", (uint8_t)s_snap.mode);
    nvs_set_u8(nvs, "level", s_snap.level_step);
    nvs_set_u8(nvs, "mute", s_snap.muted ? 1 : 0);
    nvs_set_u8(nvs, "bl", s_bl);
    nvs_set_blob(nvs, "last", s_last, sizeof(s_last));
    nvs_set_blob(nvs, "peers", &s_peers, sizeof(s_peers));
    nvs_commit(nvs);
    nvs_close(nvs);
}

static void nvs_load(void)
{
    s_snap.level_step = 4;
    s_snap.level_max = portula_codec_gain_max();
    s_bl = PORTULA_BACKLIGHT_60S;
    s_snap.backlight = s_bl;
    copy_label(s_snap.label, "No sink");
    s_snap.sample_hz = 44100;
    s_snap.jack = PORTULA_JACK_UNKNOWN;
    s_snap.battery_known = false;

    nvs_handle_t nvs;
    if (nvs_open("portula", NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    uint8_t value = 0;
    if (nvs_get_u8(nvs, "level", &value) == ESP_OK && value <= portula_codec_gain_max()) {
        s_snap.level_step = value;
    }
    if (nvs_get_u8(nvs, "mute", &value) == ESP_OK) {
        s_snap.muted = value != 0;
    }
    if (nvs_get_u8(nvs, "bl", &value) == ESP_OK && value <= PORTULA_BACKLIGHT_ALWAYS) {
        s_bl = value;
        s_snap.backlight = s_bl;
    }
    size_t len = sizeof(s_last);
    nvs_get_blob(nvs, "last", s_last, &len);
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
    s_media_due = 0;
    s_media_tries = 0;
    s_media_busy = false;
}

static void media_kick(void)
{
    if (s_hdl == 0 || s_audio) {
        return;
    }
    s_media_busy = true;
    portula_a2dp_media_check();
}

static void media_fail_later(void)
{
    s_media_busy = false;
    if (s_hdl == 0 || s_audio) {
        return;
    }
    if (s_media_tries >= MEDIA_RETRY_MAX) {
        ESP_LOGW(TAG, "a2dp media start failed");
        return;
    }
    s_media_tries++;
    s_media_due = esp_timer_get_time() + MEDIA_RETRY_US;
}

static void media_poll(void)
{
    if (s_media_due == 0 || s_media_busy) {
        return;
    }
    if (esp_timer_get_time() < s_media_due) {
        return;
    }
    s_media_due = 0;
    media_kick();
}

static void pairing_finish(bool reply, bool accept)
{
    uint8_t addr[6];
    bool pending = s_cfm_pending;
    memcpy(addr, s_cfm_addr, 6);
    s_cfm_pending = false;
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
    if (!portula_encoder_stop()) {
        ESP_LOGE(TAG, "encoder still running, mode left up");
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
    copy_label(s_snap.label, "No sink");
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

static void start_mode(void)
{
    if (!stop_mode()) {
        return;
    }
    uint8_t level;
    bool muted;
    snap_lock();
    s_snap.mode = PORTULA_MODE_LINE_BT;
    s_snap.sample_hz = 44100;
    level = s_snap.level_step;
    muted = s_snap.muted;
    snap_unlock();
    nvs_store();

    if (portula_codec_open(level, muted)) {
        snap_lock();
        s_snap.level_known = true;
        s_snap.level_max = portula_codec_gain_max();
        snap_unlock();
    } else {
        snap_lock();
        s_snap.level_known = false;
        snap_unlock();
        ESP_LOGW(TAG, "line input is not running");
    }

    if (!portula_a2dp_start()) {
        snap_lock();
        s_snap.link = PORTULA_LINK_DOWN;
        snap_unlock();
        return;
    }
    s_radio = true;
    if (!addr_zero(s_last)) {
        memcpy(s_wanted, s_last, 6);
        show_peer(s_last);
        snap_lock();
        s_snap.link = PORTULA_LINK_WAIT;
        snap_unlock();
        portula_a2dp_connect(s_last);
    }
}

static bool audio_peer(const portula_bt_evt_t *evt)
{
    if (!evt->has_cod) {
        return false;
    }
    return ((evt->cod >> 8) & 0x1f) == 0x04;
}

static bool known_peer(const uint8_t *addr)
{
    for (uint8_t i = 0; i < s_peers.count; i++) {
        if (addr_eq(s_peers.item[i].addr, addr)) {
            return true;
        }
    }
    return false;
}

static void accept_conn(const portula_bt_evt_t *evt)
{
    if (!addr_eq(evt->addr, s_wanted)) {
        portula_a2dp_disconnect(evt->addr);
        return;
    }
    s_hdl = evt->conn_hdl;
    portula_a2dp_set_conn(evt->conn_hdl, evt->mtu);
    memcpy(s_last, evt->addr, 6);
    remember(evt->addr, NULL, 0, false);
    show_peer(evt->addr);
    snap_lock();
    s_snap.link = PORTULA_LINK_WAIT;
    snap_unlock();
    nvs_store();
    media_cancel();
    media_kick();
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
            portula_encoder_stop();
            s_hdl = 0;
            portula_a2dp_set_conn(0, 0);
            snap_lock();
            s_snap.link = PORTULA_LINK_DOWN;
            copy_label(s_snap.label, "No sink");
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
                portula_encoder_start(&s_mcc);
            }
        } else {
            s_audio = false;
            portula_encoder_stop();
            if (s_hdl != 0) {
                snap_lock();
                s_snap.link = PORTULA_LINK_WAIT;
                snap_unlock();
            }
        }
        break;
    case PORTULA_BT_CFG:
        if (evt->mcc.type != ESP_A2D_MCT_SBC) {
            ESP_LOGW(TAG, "refusing non-sbc config");
            break;
        }
        s_mcc = evt->mcc;
        s_cfg = true;
        {
            uint32_t hz = portula_a2dp_rate_from_mcc(&s_mcc);
            snap_lock();
            bool change = hz != s_snap.sample_hz;
            snap_unlock();
            if (change && portula_encoder_running() && !portula_encoder_stop()) {
                ESP_LOGE(TAG, "keeping the i2s rate, encoder still running");
                break;
            }
            portula_codec_set_rate(hz);
            snap_lock();
            s_snap.sample_hz = hz;
            snap_unlock();
            if (s_audio) {
                portula_encoder_start(&s_mcc);
            }
        }
        break;
    case PORTULA_BT_FOUND:
        if (!audio_peer(evt) && !known_peer(evt->addr)) {
            break;
        }
        if (evt->has_cod && !audio_peer(evt)) {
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
            if (addr_eq(evt->addr, s_last) && s_snap.link != PORTULA_LINK_DOWN) {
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
    case PORTULA_BT_MEDIA_ACK:
        s_media_busy = false;
        if (s_hdl == 0) {
            break;
        }
        if (evt->media_cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY &&
            evt->media_status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) {
            s_media_busy = true;
            portula_a2dp_media_start();
            break;
        }
        if (evt->media_cmd == ESP_A2D_MEDIA_CTRL_START &&
            evt->media_status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) {
            s_media_tries = 0;
            break;
        }
        media_fail_later();
        break;
    case PORTULA_BT_CFM:
        if (s_cfm_pending) {
            portula_a2dp_confirm(s_cfm_addr, false);
        }
        memcpy(s_cfm_addr, evt->addr, 6);
        s_cfm_pending = true;
        snap_lock();
        s_snap.pairing = true;
        s_snap.pairing_code = evt->num_val;
        snap_unlock();
        break;
    default:
        break;
    }
}

static void handle(const bridge_msg_t *msg)
{
    switch (msg->kind) {
    case MSG_MODE:
        if (msg->mode == PORTULA_MODE_LINE_BT) {
            start_mode();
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
        portula_encoder_stop();
        portula_a2dp_disconnect(s_wanted);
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
            int step = (int)s_snap.level_step + msg->level_delta;
            if (step < 0) {
                step = 0;
            }
            if (step > (int)s_snap.level_max) {
                step = (int)s_snap.level_max;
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
        s_bl = (uint8_t)((s_bl + 1) % 3);
        s_snap.backlight = s_bl;
        snap_unlock();
        nvs_store();
        break;
    case MSG_PAIR:
        pairing_finish(true, msg->mode != 0);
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
    QueueHandle_t queue = evt->kind == PORTULA_BT_FOUND ? s_found : s_q;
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
    if (evt->kind != PORTULA_BT_FOUND) {
        ESP_LOGW(TAG, "dropped bluetooth event %u", evt->kind);
    }
    return false;
}

void portula_bridge_note_pcm(const int16_t *stereo, int frames)
{
    if (stereo == NULL || frames <= 0 || s_mu == NULL) {
        return;
    }
    int64_t now = esp_timer_get_time();
    if (now - s_meter_us < 50000) {
        return;
    }
    s_meter_us = now;

    uint8_t bins[PORTULA_METER_BINS];
    bool clip = false;
    int per = frames / PORTULA_METER_BINS;
    if (per < 1) {
        per = 1;
    }
    for (int b = 0; b < PORTULA_METER_BINS; b++) {
        int peak = 0;
        int begin = b * per;
        int end = begin + per;
        if (end > frames) {
            end = frames;
        }
        for (int i = begin; i < end; i++) {
            for (int ch = 0; ch < 2; ch++) {
                int sample = stereo[i * 2 + ch];
                if (sample == -32768) {
                    sample = 32767;
                }
                if (sample < 0) {
                    sample = -sample;
                }
                if (sample > peak) {
                    peak = sample;
                }
                if (sample >= 32760) {
                    clip = true;
                }
            }
        }
        bins[b] = (uint8_t)((peak * 255) / 32767);
    }

    snap_lock();
    memcpy(s_snap.meter, bins, sizeof(bins));
    s_snap.clip = clip;
    snap_unlock();
}

void portula_bridge_init(void)
{
    s_mu = xSemaphoreCreateMutex();
    s_q = xQueueCreate(24, sizeof(bridge_msg_t));
    s_found = xQueueCreate(8, sizeof(bridge_msg_t));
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
        .mode = PORTULA_MODE_LINE_BT,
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
        out[i].connected = s_snap.link != PORTULA_LINK_DOWN && addr_eq(s_peers.item[i].addr, s_last);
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
