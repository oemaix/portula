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

#include "portula_logic.h"

#include <stdio.h>
#include <string.h>

bool portula_addr_eq(const uint8_t *a, const uint8_t *b)
{
    if (a == NULL || b == NULL) {
        return false;
    }
    return memcmp(a, b, 6) == 0;
}

bool portula_addr_zero(const uint8_t *a)
{
    static const uint8_t zero[6];
    return a != NULL && memcmp(a, zero, 6) == 0;
}

void portula_copy_label(char *dst, size_t dst_len, const char *src)
{
    size_t i = 0;
    if (dst == NULL || dst_len == 0) {
        return;
    }
    if (src == NULL) {
        src = "";
    }
    while (i + 1 < dst_len && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void portula_format_addr(char *dst, size_t dst_len, const uint8_t addr[6])
{
    if (dst == NULL || dst_len == 0) {
        return;
    }
    if (addr == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_len, "%02x:%02x:%02x:%02x:%02x:%02x",
             addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
}

void portula_copy_bt_name(char *dst, size_t dst_len, const uint8_t *src, size_t len)
{
    size_t n = 0;
    if (dst == NULL || dst_len == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (n + 1 < dst_len && n < len && src[n] != '\0') {
        uint8_t c = src[n];
        dst[n] = (c >= 32 && c <= 126) ? (char)c : '?';
        n++;
    }
    dst[n] = '\0';
}

void portula_format_pairing_code(char *dst, size_t dst_len, uint32_t code)
{
    if (dst == NULL || dst_len == 0) {
        return;
    }
    snprintf(dst, dst_len, "%06lu", (unsigned long)code);
}

bool portula_cod_is_audio(uint32_t cod)
{
    return ((cod >> 8) & 0x1f) == 0x04;
}

bool portula_cod_is_phone(uint32_t cod)
{
    return ((cod >> 8) & 0x1f) == 0x02;
}

bool portula_inquiry_keep(bool has_cod, uint32_t cod, bool known)
{
    bool audio = has_cod && portula_cod_is_audio(cod);
    if (!audio && !known) {
        return false;
    }
    if (has_cod && !audio) {
        return false;
    }
    return true;
}

bool portula_inquiry_keep_role(bool has_cod, uint32_t cod, bool known, bool phone)
{
    if (!phone) {
        return portula_inquiry_keep(has_cod, cod, known);
    }
    if (!has_cod) {
        return known;
    }
    return portula_cod_is_audio(cod) || portula_cod_is_phone(cod);
}

bool portula_cfm_for_selected(const uint8_t addr[6], const uint8_t expect[6])
{
    return portula_addr_eq(addr, expect);
}

bool portula_accept_legacy_pin(void)
{
    return false;
}

bool portula_accept_passkey(void)
{
    return false;
}

bool portula_cfm_replace(portula_cfm_t *cfm, const uint8_t addr[6], uint32_t code, uint8_t reject_addr[6])
{
    bool reject = false;
    if (cfm == NULL || addr == NULL) {
        return false;
    }
    if (cfm->pending && reject_addr != NULL) {
        memcpy(reject_addr, cfm->addr, 6);
        reject = true;
    }
    memcpy(cfm->addr, addr, 6);
    cfm->code = code;
    cfm->pending = true;
    return reject;
}

void portula_cfm_clear(portula_cfm_t *cfm)
{
    if (cfm != NULL) {
        memset(cfm, 0, sizeof(*cfm));
    }
}

bool portula_bt_uses_discovery_queue(uint8_t kind)
{
    return kind == PORTULA_BT_FOUND;
}

bool portula_bt_drop_is_reported(uint8_t kind)
{
    return !portula_bt_uses_discovery_queue(kind);
}

bool portula_accept_wanted(const uint8_t *addr, const uint8_t *wanted)
{
    return portula_addr_eq(addr, wanted);
}

bool portula_a2d_init_ok(int state)
{
    return state == PORTULA_A2D_INIT_SUCCESS;
}

bool portula_sep_reg_ok(int state)
{
    return state == PORTULA_SEP_REG_SUCCESS;
}

bool portula_encoder_stop_result(bool task_alive, bool *stop_flag)
{
    if (stop_flag == NULL) {
        return !task_alive;
    }
    if (task_alive) {
        *stop_flag = true;
        return false;
    }
    *stop_flag = false;
    return true;
}

int portula_peer_remember(portula_peer_store_t *store, const uint8_t addr[6], const char *name, int8_t rssi, bool rssi_known)
{
    if (store == NULL || addr == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < store->count; i++) {
        if (!portula_addr_eq(store->item[i].addr, addr)) {
            continue;
        }
        if (name != NULL && name[0] != '\0') {
            portula_copy_label(store->item[i].name, PORTULA_LABEL_LEN, name);
        }
        if (rssi_known) {
            store->item[i].rssi = rssi;
            store->item[i].rssi_known = true;
        }
        return 1;
    }
    if (store->count >= PORTULA_PEER_MAX) {
        return 0;
    }
    portula_peer_slot_t *slot = &store->item[store->count++];
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->addr, addr, 6);
    if (name != NULL && name[0] != '\0') {
        portula_copy_label(slot->name, PORTULA_LABEL_LEN, name);
    } else {
        portula_format_addr(slot->name, PORTULA_LABEL_LEN, addr);
    }
    slot->rssi = rssi;
    slot->rssi_known = rssi_known;
    return 2;
}

bool portula_peer_known(const portula_peer_store_t *store, const uint8_t addr[6])
{
    if (store == NULL || addr == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < store->count; i++) {
        if (portula_addr_eq(store->item[i].addr, addr)) {
            return true;
        }
    }
    return false;
}

bool portula_peer_forget(portula_peer_store_t *store, const uint8_t addr[6])
{
    if (store == NULL || addr == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < store->count; i++) {
        if (!portula_addr_eq(store->item[i].addr, addr)) {
            continue;
        }
        uint8_t tail = (uint8_t)(store->count - i - 1);
        if (tail > 0) {
            memmove(&store->item[i], &store->item[i + 1], tail * sizeof(store->item[0]));
        }
        store->count--;
        memset(&store->item[store->count], 0, sizeof(store->item[0]));
        return true;
    }
    return false;
}

void portula_peer_clear(portula_peer_store_t *store)
{
    if (store != NULL) {
        memset(store, 0, sizeof(*store));
    }
}

int portula_device_row(int index, int peer_count)
{
    if (peer_count < 0) {
        peer_count = 0;
    }
    if (index == 0) {
        return PORTULA_DEV_SEARCH;
    }
    if (peer_count == 0 || index < 0) {
        return PORTULA_DEV_NONE;
    }
    if (index <= peer_count) {
        return PORTULA_DEV_PEER;
    }
    if (index == peer_count + 1) {
        return PORTULA_DEV_FORGET;
    }
    if (index == peer_count + 2) {
        return PORTULA_DEV_CLEAR;
    }
    return PORTULA_DEV_NONE;
}

const char *portula_peer_name(const portula_peer_store_t *store, const uint8_t addr[6])
{
    if (store == NULL || addr == NULL) {
        return NULL;
    }
    for (uint8_t i = 0; i < store->count; i++) {
        if (portula_addr_eq(store->item[i].addr, addr) && store->item[i].name[0] != '\0') {
            return store->item[i].name;
        }
    }
    return NULL;
}

void portula_meter_from_pcm(const int16_t *stereo, int frames, uint8_t bins[PORTULA_METER_BINS], bool *clip)
{
    bool clipped = false;
    if (bins == NULL) {
        return;
    }
    memset(bins, 0, PORTULA_METER_BINS);
    if (stereo == NULL || frames <= 0) {
        if (clip != NULL) {
            *clip = false;
        }
        return;
    }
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
                    clipped = true;
                }
            }
        }
        bins[b] = (uint8_t)((peak * 255) / 32767);
    }
    if (clip != NULL) {
        *clip = clipped;
    }
}

void portula_downmix(const int16_t *stereo, int16_t *mono, int frames)
{
    if (stereo == NULL || mono == NULL || frames <= 0) {
        return;
    }
    for (int i = 0; i < frames; i++) {
        int32_t sum = (int32_t)stereo[i * 2] + (int32_t)stereo[i * 2 + 1];
        mono[i] = (int16_t)(sum / 2);
    }
}

void portula_zero_pcm(int16_t *stereo, int frames)
{
    if (stereo == NULL || frames <= 0) {
        return;
    }
    memset(stereo, 0, (size_t)frames * 2 * sizeof(int16_t));
}

int portula_clamp_level(int step, int max_step)
{
    if (step < 0) {
        return 0;
    }
    if (max_step < 0) {
        max_step = 0;
    }
    if (step > max_step) {
        return max_step;
    }
    return step;
}

int portula_step_level(int step, int delta, int max_step)
{
    return portula_clamp_level(step + delta, max_step);
}

portula_action_t portula_face_action(int index)
{
    switch (index) {
    case 0:
        return PORTULA_ACTION_BACK;
    case 1:
        return PORTULA_ACTION_NEXT;
    case 2:
        return PORTULA_ACTION_ACTIVATE;
    default:
        return 0;
    }
}

uint8_t portula_cycle_backlight(uint8_t value)
{
    return (uint8_t)((value + 1) % 3);
}

int64_t portula_dim_after_us(uint8_t backlight)
{
    if (backlight == PORTULA_BACKLIGHT_30S) {
        return 30 * 1000000LL;
    }
    if (backlight == PORTULA_BACKLIGHT_ALWAYS) {
        return 0;
    }
    return 60 * 1000000LL;
}

const char *portula_backlight_name(uint8_t value)
{
    if (value == PORTULA_BACKLIGHT_30S) {
        return "30 s";
    }
    if (value == PORTULA_BACKLIGHT_ALWAYS) {
        return "On";
    }
    return "60 s";
}

const char *portula_link_name(int link)
{
    if (link == 2) {
        return "link up";
    }
    if (link == 1) {
        return "link wait";
    }
    return "link down";
}

const char *portula_rate_name(uint32_t hz)
{
    if (hz == 48000) {
        return "48 kHz";
    }
    return "44.1 kHz";
}

int portula_signal_bars(int8_t rssi)
{
    if (rssi >= -55) {
        return 4;
    }
    if (rssi >= -65) {
        return 3;
    }
    if (rssi >= -75) {
        return 2;
    }
    return 1;
}

int portula_nav_rows(portula_screen_t screen, int peer_count)
{
    if (peer_count < 0) {
        peer_count = 0;
    }
    if (screen == PORTULA_SCREEN_MENU) {
        return 3;
    }
    if (screen == PORTULA_SCREEN_SETTINGS) {
        return 2;
    }
    if (screen == PORTULA_SCREEN_DEVICES) {
        /* Search, one row per peer, then Forget and Clear all. */
        return peer_count > 0 ? 1 + peer_count + 2 : 1;
    }
    if (screen == PORTULA_SCREEN_HOME) {
        return 3;
    }
    return 0;
}

static int wrap_index(int index, int count, int dir)
{
    if (count <= 0) {
        return 0;
    }
    index += dir;
    if (index < 0) {
        return count - 1;
    }
    if (index >= count) {
        return 0;
    }
    return index;
}

void portula_nav_apply(portula_nav_t *nav, portula_action_t action, bool pairing, int peer_count, bool focused_connected)
{
    if (nav == NULL) {
        return;
    }
    nav->cmd = PORTULA_NAV_NONE;
    nav->level_delta = 0;
    if (pairing) {
        if (action == PORTULA_ACTION_ACTIVATE) {
            nav->cmd = PORTULA_NAV_PAIR_YES;
        } else if (action == PORTULA_ACTION_BACK) {
            nav->cmd = PORTULA_NAV_PAIR_NO;
        }
        return;
    }
    if (nav->screen == PORTULA_SCREEN_HOME && nav->captured) {
        if (action == PORTULA_ACTION_NEXT) {
            nav->cmd = PORTULA_NAV_LEVEL;
            nav->level_delta = 1;
        } else if (action == PORTULA_ACTION_ACTIVATE) {
            nav->cmd = nav->playback ? PORTULA_NAV_PLAY : PORTULA_NAV_MUTE;
        } else if (action == PORTULA_ACTION_BACK) {
            nav->captured = false;
        }
        return;
    }
    if (action == PORTULA_ACTION_BACK) {
        if (nav->screen == PORTULA_SCREEN_DIAG) {
            nav->screen = PORTULA_SCREEN_SETTINGS;
        } else if (nav->screen != PORTULA_SCREEN_HOME) {
            nav->screen = PORTULA_SCREEN_HOME;
            nav->focus = 0;
        }
        nav->captured = false;
        return;
    }
    int count = portula_nav_rows(nav->screen, peer_count);
    if (action == PORTULA_ACTION_NEXT) {
        nav->focus = wrap_index(nav->focus, count, 1);
        if (nav->screen == PORTULA_SCREEN_DEVICES &&
            portula_device_row(nav->focus, peer_count) == PORTULA_DEV_PEER) {
            nav->peer_index = nav->focus - 1;
        }
        return;
    }
    if (action != PORTULA_ACTION_ACTIVATE) {
        return;
    }
    if (nav->screen == PORTULA_SCREEN_HOME) {
        if (nav->focus == 0) {
            nav->screen = PORTULA_SCREEN_MENU;
            nav->focus = 0;
        } else if (nav->focus == 1) {
            nav->screen = PORTULA_SCREEN_DEVICES;
            nav->focus = 0;
        } else {
            nav->captured = true;
        }
        return;
    }
    if (nav->screen == PORTULA_SCREEN_MENU) {
        if (nav->focus == 0) {
            nav->cmd = PORTULA_NAV_LINE_BT;
            nav->screen = PORTULA_SCREEN_HOME;
            nav->focus = 0;
        } else if (nav->focus == 1) {
            nav->cmd = PORTULA_NAV_BT_JACK;
            nav->screen = PORTULA_SCREEN_HOME;
            nav->focus = 0;
        } else {
            nav->screen = PORTULA_SCREEN_SETTINGS;
            nav->focus = 0;
        }
        return;
    }
    if (nav->screen == PORTULA_SCREEN_SETTINGS) {
        if (nav->focus == 0) {
            nav->cmd = PORTULA_NAV_BACKLIGHT;
        } else {
            nav->screen = PORTULA_SCREEN_DIAG;
            nav->focus = 0;
        }
        return;
    }
    if (nav->screen == PORTULA_SCREEN_DEVICES) {
        int row = portula_device_row(nav->focus, peer_count);
        if (row == PORTULA_DEV_SEARCH) {
            nav->cmd = PORTULA_NAV_INQUIRY;
        } else if (row == PORTULA_DEV_PEER) {
            nav->peer_index = nav->focus - 1;
            nav->cmd = focused_connected ? PORTULA_NAV_DISCONNECT : PORTULA_NAV_CONNECT;
        } else if (row == PORTULA_DEV_FORGET && nav->peer_index >= 0 && nav->peer_index < peer_count) {
            nav->cmd = PORTULA_NAV_FORGET;
        } else if (row == PORTULA_DEV_CLEAR) {
            nav->cmd = PORTULA_NAV_CLEAR;
        }
    }
}

portula_key_out_t portula_key_poll(portula_key_state_t *key, bool pressed, int64_t now, bool dimmed, bool captured, portula_action_t *emitted)
{
    if (key == NULL) {
        return PORTULA_KEY_NONE;
    }
    if (pressed && !key->down) {
        key->down = true;
        key->down_at = now;
        key->long_sent = false;
        key->repeated = false;
        key->next_repeat = now + PORTULA_REPEAT_FIRST_US;
        if (dimmed) {
            key->swallow = true;
            return PORTULA_KEY_WAKE;
        }
        key->swallow = false;
        return PORTULA_KEY_NONE;
    }
    if (!pressed && key->down) {
        key->down = false;
        if (key->swallow) {
            key->swallow = false;
            return PORTULA_KEY_NONE;
        }
        if (!key->long_sent && !key->repeated && emitted != NULL) {
            *emitted = key->action;
            return PORTULA_KEY_EMIT;
        }
        return PORTULA_KEY_NONE;
    }
    if (!pressed || key->swallow) {
        return PORTULA_KEY_NONE;
    }
    if (captured && !key->long_sent && key->action == PORTULA_ACTION_NEXT &&
        now >= key->next_repeat) {
        key->repeated = true;
        key->next_repeat = now + PORTULA_REPEAT_NEXT_US;
        if (emitted != NULL) {
            *emitted = key->action;
        }
        return PORTULA_KEY_EMIT;
    }
    return PORTULA_KEY_NONE;
}

void portula_media_cancel(portula_media_t *media)
{
    if (media == NULL) {
        return;
    }
    media->due = 0;
    media->tries = 0;
    media->busy = false;
}

portula_media_step_t portula_media_kick(portula_media_t *media, bool have_link, bool audio)
{
    if (media == NULL || !have_link || audio) {
        return PORTULA_MEDIA_IDLE;
    }
    media->busy = true;
    return PORTULA_MEDIA_CHECK;
}

portula_media_step_t portula_media_fail_later(portula_media_t *media, bool have_link, bool audio, int64_t now)
{
    if (media == NULL) {
        return PORTULA_MEDIA_IDLE;
    }
    media->busy = false;
    if (!have_link || audio) {
        return PORTULA_MEDIA_IDLE;
    }
    if (media->tries >= PORTULA_MEDIA_RETRY_MAX) {
        return PORTULA_MEDIA_EXHAUSTED;
    }
    media->tries++;
    media->due = now + PORTULA_MEDIA_RETRY_US;
    return PORTULA_MEDIA_IDLE;
}

portula_media_step_t portula_media_poll(portula_media_t *media, bool have_link, bool audio, int64_t now)
{
    if (media == NULL || media->due == 0 || media->busy) {
        return PORTULA_MEDIA_IDLE;
    }
    if (now < media->due) {
        return PORTULA_MEDIA_IDLE;
    }
    media->due = 0;
    return portula_media_kick(media, have_link, audio);
}

portula_media_step_t portula_media_on_ack(portula_media_t *media, bool have_link, bool audio, uint8_t cmd, uint8_t status, int64_t now)
{
    if (media == NULL) {
        return PORTULA_MEDIA_IDLE;
    }
    media->busy = false;
    if (!have_link) {
        return PORTULA_MEDIA_IDLE;
    }
    if (cmd == PORTULA_MEDIA_CMD_CHECK && status == PORTULA_MEDIA_ACK_SUCCESS) {
        media->busy = true;
        return PORTULA_MEDIA_START;
    }
    if (cmd == PORTULA_MEDIA_CMD_START && status == PORTULA_MEDIA_ACK_SUCCESS) {
        media->tries = 0;
        return PORTULA_MEDIA_IDLE;
    }
    return portula_media_fail_later(media, have_link, audio, now);
}

void portula_sbc_local_caps(portula_sbc_caps_t *caps)
{
    if (caps == NULL) {
        return;
    }
    caps->seid = 0;
    caps->samp_freq = (uint8_t)(PORTULA_SBC_SF_44 | PORTULA_SBC_SF_48);
    caps->ch_mode = (uint8_t)(PORTULA_SBC_CH_MONO | PORTULA_SBC_CH_DUAL | PORTULA_SBC_CH_STEREO | PORTULA_SBC_CH_JOINT);
    caps->block_len = (uint8_t)(PORTULA_SBC_BLK_16 | PORTULA_SBC_BLK_12 | PORTULA_SBC_BLK_8 | PORTULA_SBC_BLK_4);
    caps->num_subbands = (uint8_t)(PORTULA_SBC_SUB_4 | PORTULA_SBC_SUB_8);
    caps->alloc_mthd = (uint8_t)(PORTULA_SBC_ALLOC_SNR | PORTULA_SBC_ALLOC_LOUD);
    caps->min_bitpool = 2;
    caps->max_bitpool = 53;
}

uint8_t portula_sbc_seid(int aac_up)
{
    if (aac_up >= 2) {
        return 2;
    }
    if (aac_up == 1) {
        return 1;
    }
    return 0;
}

uint32_t portula_rate_from_sbc(bool is_sbc, uint8_t samp_freq)
{
    if (!is_sbc) {
        return 44100;
    }
    if ((samp_freq & PORTULA_SBC_SF_48) && !(samp_freq & PORTULA_SBC_SF_44)) {
        return 48000;
    }
    return 44100;
}

int portula_sbc_blocks(uint8_t mask)
{
    if (mask & PORTULA_SBC_BLK_16) {
        return 16;
    }
    if (mask & PORTULA_SBC_BLK_12) {
        return 12;
    }
    if (mask & PORTULA_SBC_BLK_8) {
        return 8;
    }
    return 4;
}

void portula_sbc_choose(portula_sbc_choice_t *out, bool is_sbc, uint8_t samp_freq, uint8_t ch_mode, uint8_t block_len, uint8_t num_subbands, uint8_t alloc_mthd, uint8_t max_bitpool)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->sample_hz = portula_rate_from_sbc(is_sbc, samp_freq);
    out->blocks = portula_sbc_blocks(block_len);
    out->subbands = (num_subbands & PORTULA_SBC_SUB_4) && !(num_subbands & PORTULA_SBC_SUB_8) ? 4 : 8;
    out->frames = out->blocks * out->subbands;
    out->bitpool = max_bitpool;
    if (out->bitpool < 2 || out->bitpool > 53) {
        out->bitpool = 35;
    }
    if (ch_mode & PORTULA_SBC_CH_JOINT) {
        out->channel = PORTULA_SBC_MODE_JOINT;
    } else if (ch_mode & PORTULA_SBC_CH_STEREO) {
        out->channel = PORTULA_SBC_MODE_STEREO;
    } else if (ch_mode & PORTULA_SBC_CH_DUAL) {
        out->channel = PORTULA_SBC_MODE_DUAL;
    } else {
        out->channel = PORTULA_SBC_MODE_MONO;
        out->mono = true;
    }
    if ((alloc_mthd & PORTULA_SBC_ALLOC_SNR) && !(alloc_mthd & PORTULA_SBC_ALLOC_LOUD)) {
        out->alloc = PORTULA_SBC_SNR;
    } else {
        out->alloc = PORTULA_SBC_LOUDNESS;
    }
}

uint8_t portula_sbc_air_bitpool(uint8_t min_pool, uint8_t max_pool)
{
    uint8_t hi = max_pool;
    uint8_t lo = min_pool;
    if (hi < 2 || hi > 53) {
        hi = 53;
    }
    if (lo < 2 || lo > hi) {
        lo = 2;
    }
    uint8_t pool = hi;
    if (pool > PORTULA_SBC_AIR_BITPOOL) {
        pool = PORTULA_SBC_AIR_BITPOOL;
    }
    if (pool < lo) {
        pool = lo;
    }
    return pool;
}

void portula_aac_local_caps(portula_aac_caps_t *caps, uint8_t seid, bool rate_48)
{
    if (caps == NULL) {
        return;
    }
    memset(caps, 0, sizeof(*caps));
    caps->seid = seid;
    caps->obj_type = PORTULA_AAC_OBJ_4_LC;
    if (rate_48) {
        caps->samp_freq2 = PORTULA_AAC_SF2_48;
    } else {
        caps->samp_freq1 = PORTULA_AAC_SF1_44;
    }
    caps->ch = (uint8_t)(PORTULA_AAC_CH_1 | PORTULA_AAC_CH_2);
    caps->br1 = 0x01;
    caps->br2 = 0xf4;
    caps->br3 = 0x00;
}

int portula_aac_bitrate_of(uint8_t br1, uint8_t br2, uint8_t br3)
{
    return ((br1 & 0x7f) << 16) | ((int)br2 << 8) | (int)br3;
}

static int aac_floor(uint32_t sample_hz, bool stereo)
{
    /* esp_aac_enc.h: 44.1 kHz mono 57000, 48 kHz mono 59000. Stereo is twice that. */
    int mono = sample_hz == 48000 ? 59000 : 57000;
    return stereo ? mono * 2 : mono;
}

int portula_aac_air_bitrate(int negotiated, uint32_t sample_hz, bool stereo)
{
    int lo = aac_floor(sample_hz, stereo);
    if (negotiated <= 0 || negotiated > PORTULA_AAC_AIR_BITRATE) {
        return PORTULA_AAC_AIR_BITRATE;
    }
    if (negotiated < lo) {
        return lo;
    }
    return negotiated;
}

uint16_t portula_aac_tx_limit(uint16_t mtu)
{
    if (mtu <= PORTULA_AAC_LATM_OVERHEAD) {
        return 0;
    }
    return (uint16_t)(mtu - PORTULA_AAC_LATM_OVERHEAD);
}

void portula_aac_choose(portula_aac_choice_t *out, bool is_aac, uint8_t obj_type, uint8_t samp_freq1, uint8_t samp_freq2, uint8_t ch, uint8_t br1, uint8_t br2, uint8_t br3)
{
    bool lc;
    bool stereo;
    bool mono;
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->frames = PORTULA_AAC_FRAME;
    out->sample_hz = 44100;
    out->bitrate = PORTULA_AAC_AIR_BITRATE;
    lc = (obj_type & PORTULA_AAC_OBJ_4_LC) != 0 || (obj_type & PORTULA_AAC_OBJ_2_LC) != 0;
    stereo = (ch & PORTULA_AAC_CH_2) != 0;
    mono = (ch & PORTULA_AAC_CH_1) != 0;
    if (!is_aac || !lc || (!stereo && !mono)) {
        return;
    }
    if ((samp_freq2 & PORTULA_AAC_SF2_48) && !(samp_freq1 & PORTULA_AAC_SF1_44)) {
        out->sample_hz = 48000;
    } else if (samp_freq1 & PORTULA_AAC_SF1_44) {
        out->sample_hz = 44100;
    } else {
        return;
    }
    out->mono = mono && !stereo;
    out->bitrate = portula_aac_air_bitrate(portula_aac_bitrate_of(br1, br2, br3), out->sample_hz, !out->mono);
    out->ok = true;
}

const char *portula_codec_name(uint8_t codec)
{
    if (codec == PORTULA_CODEC_AAC) {
        return "AAC";
    }
    return "SBC";
}

uint8_t portula_gain_max(void)
{
    return PORTULA_GAIN_MAX;
}

uint8_t portula_gain_clamp(uint8_t step)
{
    if (step > PORTULA_GAIN_MAX) {
        return PORTULA_GAIN_MAX;
    }
    return step;
}

uint8_t portula_pga_reg(uint8_t step)
{
    step = portula_gain_clamp(step);
    return (uint8_t)((step << 4) | step);
}

uint8_t portula_adc_ctrl(bool muted)
{
    /* Soft ramp off. The default −96 dB stays in force until a 0 dB write
     * lands while LRCK is running (P-0065). */
    return muted ? 0x04 : 0x00;
}

uint8_t portula_es8388_adc_power(void)
{
    return 0x00;
}

uint8_t portula_es8388_dig_hold(void)
{
    /* ADC and DAC digital held in reset until MCLK and LRCK exist (P-0077). */
    return 0xF3;
}

uint8_t portula_es8388_dig_run(void)
{
    /* ADC DLL, state machine, and serial port running. DAC stays down.
     * Bit 7 stays clear: setting it stalls I2C (P-0076). */
    return 0x55;
}

uint8_t portula_es8388_dac_run(void)
{
    /* Bit 7 through 0: adc_DigPDN, dac_DigPDN, adc_stm_rst, dac_stm_rst,
     * ADCDLL_PDN, DACDLL_PDN, adcVref_PDN, dacVref_PDN. A 1 holds that block
     * down. 0x55 leaves the four DAC bits set (P-0095). */
    return 0x00;
}

uint8_t portula_es8388_same_lrck(void)
{
    /* One LRCK pin. The default leaves the ADC word clock separate (P-0077). */
    return 0x80;
}

bool portula_es8388_levels_ready(uint8_t reg3, uint8_t reg14)
{
    /* 0xFC leaves the ADC analog down. 0x30 leaves both high-pass filters on (P-0082). */
    return reg3 == portula_es8388_adc_power() && reg14 == 0x00;
}

bool portula_a1s_clock_running(int edges)
{
    return edges >= PORTULA_A1S_EDGE_MIN;
}

portula_a1s_asdout_t portula_a1s_asdout_result(int edges35, int edges27, int edges25)
{
    if (portula_a1s_clock_running(edges35)) {
        return PORTULA_A1S_ASDOUT_TOGGLE;
    }
    if (portula_a1s_clock_running(edges27) && portula_a1s_clock_running(edges25)) {
        return PORTULA_A1S_ASDOUT_STILL;
    }
    return PORTULA_A1S_ASDOUT_NO_CLOCK;
}

portula_a1s_master_t portula_a1s_master_result(int edges27, int edges5, int edges25)
{
    if (edges27 >= PORTULA_A1S_EDGE_MIN && edges5 < PORTULA_A1S_EDGE_MIN) {
        return PORTULA_A1S_MASTER_GPIO27;
    }
    if (edges5 >= PORTULA_A1S_EDGE_MIN && edges27 < PORTULA_A1S_EDGE_MIN) {
        return PORTULA_A1S_MASTER_GPIO5;
    }
    if (edges27 < PORTULA_A1S_EDGE_MIN && edges5 < PORTULA_A1S_EDGE_MIN && edges25 < PORTULA_A1S_EDGE_MIN) {
        return PORTULA_A1S_MASTER_STILL;
    }
    return PORTULA_A1S_MASTER_UNSPLIT;
}

bool portula_a1s_capture_moving(bool opened, int timeouts, int samples, int changed, int lo, int hi)
{
    return opened && timeouts == 0 && samples > 0 && changed >= PORTULA_A1S_CHANGE_MIN &&
           (hi - lo) > PORTULA_A1S_SPAN_MIN;
}

bool portula_a1s_capture_exact_zero(int samples, int changed, int lo, int hi)
{
    return samples > 0 && changed == 0 && lo == 0 && hi == 0;
}

bool portula_rate_ok(uint32_t hz)
{
    return hz == 44100 || hz == 48000;
}

uint8_t portula_dac_vol(uint8_t step)
{
    step = portula_gain_clamp(step);
    return (uint8_t)((portula_gain_max() - step) * 12);
}

uint8_t portula_dac_silence(void)
{
    return 0xC0;
}

uint8_t portula_es8388_hp_power(bool lout1)
{
    /* Bit 7 and bit 6 clear: both DACs up. LOUT1 is bit 5, ROUT1 bit 4,
     * LOUT2 bit 3, ROUT2 bit 2. The other pair stays disabled. */
    return lout1 ? 0x30 : 0x0C;
}

int portula_es8388_play_writes(bool lout1, uint8_t step, portula_codec_write_t *out, int cap)
{
    if (out == NULL || cap < 15) {
        return -1;
    }
    uint8_t vol = portula_dac_vol(step);
    uint8_t left = lout1 ? 0x2E : 0x30;
    uint8_t right = lout1 ? 0x2F : 0x31;
    const portula_codec_write_t seq[15] = {
        {0x00, 0x80, 5},
        {0x00, 0x17, 50},
        {0x00, 0x16, 0},
        {0x01, 0x00, 0},
        {0x02, 0xF3, 0},
        {0x08, 0x00, 0},
        {0x04, portula_es8388_hp_power(lout1), 0},
        /* Register 23: I2S, 16-bit. Register 24: MCLK/LRCK 256. */
        {0x17, 0x18, 0},
        {0x18, 0x02, 0},
        {0x1A, vol, 0},
        {0x1B, vol, 0},
        /* LD2LO and RD2RO. The default leaves the DAC out of the mixer. */
        {0x27, 0xB8, 0},
        {0x2A, 0xB8, 0},
        /* Analog volume 0 dB on the headphone pair only. */
        {left, 0x1E, 0},
        {right, 0x1E, 0},
    };
    memcpy(out, seq, sizeof(seq));
    return 15;
}

int portula_es8388_writes(uint8_t gain, bool muted, portula_codec_write_t *out, int cap)
{
    if (out == NULL || cap < 16) {
        return -1;
    }
    uint8_t pga = portula_pga_reg(gain);
    uint8_t adc = portula_adc_ctrl(muted);
    const portula_codec_write_t seq[16] = {
        {0x00, 0x80, 5},
        {0x00, 0x17, 50},
        {0x00, 0x16, 0},
        {0x01, 0x00, 0},
        {0x02, 0xF3, 0},
        {0x08, 0x00, 0},
        {0x04, 0xC0, 0},
        {0x0C, 0x0C, 0},
        {0x0D, 0x02, 0},
        {0x0A, 0x00, 0},
        {0x0B, 0x00, 0},
        {0x09, pga, 0},
        {0x10, 0x00, 0},
        {0x11, 0x00, 0},
        {0x12, 0x00, 0},
        {0x0F, adc, 0},
    };
    memcpy(out, seq, sizeof(seq));
    return 16;
}

bool portula_nvs_erase_before_retry(int32_t err)
{
    return err == PORTULA_NVS_NO_FREE_PAGES || err == PORTULA_NVS_NEW_VERSION;
}

bool portula_gpio_ok(int pin)
{
    return pin >= 0 && pin <= 39;
}

uint16_t portula_swap16(uint16_t color)
{
    return (uint16_t)((color << 8) | (color >> 8));
}

uint32_t portula_backlight_duty(bool full)
{
    return full ? PORTULA_BACKLIGHT_DUTY_FULL : PORTULA_BACKLIGHT_DUTY_DIM;
}

bool portula_clip_rect(int *x, int *y, int *w, int *h)
{
    if (x == NULL || y == NULL || w == NULL || h == NULL) {
        return false;
    }
    if (*w <= 0 || *h <= 0) {
        return false;
    }
    if (*x < 0) {
        *w += *x;
        *x = 0;
    }
    if (*y < 0) {
        *h += *y;
        *y = 0;
    }
    if (*x + *w > PORTULA_PANEL_W) {
        *w = PORTULA_PANEL_W - *x;
    }
    if (*y + *h > PORTULA_PANEL_H) {
        *h = PORTULA_PANEL_H - *y;
    }
    return *w > 0 && *h > 0;
}

int portula_scratch_rows(int width)
{
    if (width <= 0) {
        return 0;
    }
    int line_bytes = width * 2;
    if (line_bytes <= 0 || line_bytes > PORTULA_SCRATCH_BYTES) {
        return 0;
    }
    return PORTULA_SCRATCH_BYTES / line_bytes;
}
