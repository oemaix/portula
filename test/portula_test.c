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

#include "portula_font.h"
#include "portula_logic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_failed;
static int s_passed;

static void check(int cond, const char *expr, const char *file, int line)
{
    if (cond) {
        s_passed++;
        return;
    }
    fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
    s_failed++;
}

#define CHECK(cond) check((cond), #cond, __FILE__, __LINE__)

static void test_names_and_addresses(void)
{
    uint8_t a[6] = {0x01, 0x02, 0x0a, 0x10, 0xff, 0x00};
    uint8_t b[6] = {0x01, 0x02, 0x0a, 0x10, 0xff, 0x00};
    uint8_t z[6] = {0};
    char label[PORTULA_LABEL_LEN];
    char long_name[80];

    CHECK(portula_addr_eq(a, b));
    b[5] = 1;
    CHECK(!portula_addr_eq(a, b));
    CHECK(!portula_addr_eq(NULL, a));
    CHECK(portula_addr_zero(z));
    CHECK(!portula_addr_zero(a));
    CHECK(!portula_addr_zero(NULL));

    memset(long_name, 'n', sizeof(long_name));
    long_name[79] = '\0';
    portula_copy_label(label, sizeof(label), long_name);
    CHECK(strlen(label) == PORTULA_LABEL_LEN - 1);
    CHECK(label[PORTULA_LABEL_LEN - 1] == '\0');
    portula_copy_label(label, sizeof(label), NULL);
    CHECK(label[0] == '\0');

    portula_format_addr(label, sizeof(label), a);
    CHECK(strcmp(label, "01:02:0a:10:ff:00") == 0);

    uint8_t raw[] = {'P', 'o', 0x01, 't', 127, 'a', 0};
    portula_copy_bt_name(label, sizeof(label), raw, sizeof(raw));
    CHECK(strcmp(label, "Po?t?a") == 0);
    portula_copy_bt_name(label, sizeof(label), NULL, 4);
    CHECK(label[0] == '\0');
    memset(raw, 'A', sizeof(raw));
    portula_copy_bt_name(label, sizeof(label), raw, 80);
    CHECK(strlen(label) == 47);

    portula_format_pairing_code(label, sizeof(label), 42);
    CHECK(strcmp(label, "000042") == 0);
    portula_format_pairing_code(label, sizeof(label), 0);
    CHECK(strcmp(label, "000000") == 0);
}

static void test_inquiry_and_pairing(void)
{
    uint8_t selected[6] = {1, 2, 3, 4, 5, 6};
    uint8_t other[6] = {9, 9, 9, 9, 9, 9};
    portula_cfm_t cfm;
    uint8_t rejected[6];

    CHECK(portula_cod_is_audio(0x000400));
    CHECK(portula_cod_is_audio(0x000420));
    CHECK(!portula_cod_is_audio(0x000200));
    CHECK(!portula_cod_is_audio(0));

    CHECK(!portula_inquiry_keep(false, 0, false));
    CHECK(portula_inquiry_keep(false, 0, true));
    CHECK(portula_inquiry_keep(true, 0x000400, false));
    CHECK(!portula_inquiry_keep(true, 0x000200, true));
    CHECK(!portula_inquiry_keep(true, 0x000200, false));
    CHECK(portula_cod_is_phone(0x000200));
    CHECK(!portula_cod_is_phone(0x000400));
    CHECK(portula_inquiry_keep_role(true, 0x000200, false, true));
    CHECK(portula_inquiry_keep_role(true, 0x000400, false, true));
    CHECK(!portula_inquiry_keep_role(true, 0x000100, false, true));
    CHECK(portula_inquiry_keep_role(false, 0, true, true));
    CHECK(!portula_inquiry_keep_role(false, 0, false, true));
    CHECK(!portula_inquiry_keep_role(true, 0x000200, true, false));

    CHECK(portula_cfm_for_selected(selected, selected));
    CHECK(!portula_cfm_for_selected(other, selected));
    CHECK(!portula_cfm_for_selected(NULL, selected));
    CHECK(!portula_accept_legacy_pin());
    CHECK(!portula_accept_passkey());
    CHECK(portula_accept_wanted(selected, selected));
    CHECK(!portula_accept_wanted(other, selected));
    CHECK(!portula_accept_wanted(NULL, selected));

    memset(&cfm, 0, sizeof(cfm));
    CHECK(!portula_cfm_replace(&cfm, selected, 123456, rejected));
    CHECK(cfm.pending);
    CHECK(cfm.code == 123456);
    CHECK(portula_cfm_replace(&cfm, other, 7, rejected));
    CHECK(portula_addr_eq(rejected, selected));
    CHECK(portula_addr_eq(cfm.addr, other));
    CHECK(cfm.code == 7);
    portula_cfm_clear(&cfm);
    CHECK(!cfm.pending);
    CHECK(cfm.code == 0);

    CHECK(portula_bt_uses_discovery_queue(PORTULA_BT_FOUND));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_CONN));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_AUDIO));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_CFG));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_NAME));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_DISC_DONE));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_MEDIA_ACK));
    CHECK(!portula_bt_uses_discovery_queue(PORTULA_BT_CFM));
}

static void test_peers(void)
{
    portula_peer_store_t store;
    uint8_t addr[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    memset(&store, 0, sizeof(store));

    CHECK(portula_peer_remember(&store, addr, "", -40, true) == 2);
    CHECK(store.count == 1);
    CHECK(strcmp(store.item[0].name, "10:20:30:40:50:60") == 0);
    CHECK(store.item[0].rssi_known);
    CHECK(portula_peer_known(&store, addr));
    CHECK(portula_peer_remember(&store, addr, "Sink", -50, true) == 1);
    CHECK(store.count == 1);
    CHECK(strcmp(portula_peer_name(&store, addr), "Sink") == 0);
    CHECK(store.item[0].rssi == -50);
    CHECK(portula_peer_remember(&store, addr, "", 0, false) == 1);
    CHECK(strcmp(store.item[0].name, "Sink") == 0);
    CHECK(store.item[0].rssi == -50);
    uint8_t other[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x61};
    CHECK(portula_peer_remember(&store, other, "Other", 0, false) == 2);
    CHECK(portula_peer_forget(&store, addr));
    CHECK(store.count == 1);
    CHECK(strcmp(store.item[0].name, "Other") == 0);
    CHECK(!portula_peer_forget(&store, addr));
    portula_peer_clear(&store);
    CHECK(store.count == 0);
    addr[5] = 0x60;
    CHECK(portula_peer_remember(&store, addr, "Sink", -50, true) == 2);

    {
        int bad = 0;
        for (uint8_t i = 1; i < PORTULA_PEER_MAX; i++) {
            addr[5] = (uint8_t)(0x60 + i);
            if (portula_peer_remember(&store, addr, "n", 0, false) != 2) {
                bad++;
            }
        }
        CHECK(bad == 0);
    }
    CHECK(store.count == PORTULA_PEER_MAX);
    addr[5] = 0xff;
    CHECK(portula_peer_remember(&store, addr, "overflow", 0, true) == 0);
    CHECK(store.count == PORTULA_PEER_MAX);
    CHECK(!portula_peer_known(&store, addr));
}

static void test_pcm(void)
{
    int16_t stereo[16];
    int16_t mono[8];
    uint8_t bins[PORTULA_METER_BINS];
    bool clip = true;

    memset(stereo, 0, sizeof(stereo));
    portula_meter_from_pcm(stereo, 8, bins, &clip);
    CHECK(!clip);
    CHECK(memcmp(bins, (uint8_t[PORTULA_METER_BINS]){0}, sizeof(bins)) == 0);

    stereo[0] = 32767;
    stereo[1] = 0;
    portula_meter_from_pcm(stereo, 8, bins, &clip);
    CHECK(clip);
    CHECK(bins[0] == 255);
    CHECK(bins[1] == 0);

    stereo[0] = 32759;
    portula_meter_from_pcm(stereo, 8, bins, &clip);
    CHECK(!clip);

    stereo[0] = -32768;
    portula_meter_from_pcm(stereo, 1, bins, &clip);
    CHECK(clip);
    CHECK(bins[0] == 255);
    CHECK(bins[1] == 0);

    stereo[0] = 16384;
    stereo[1] = 0;
    portula_meter_from_pcm(stereo, 8, bins, &clip);
    CHECK(bins[0] == (uint8_t)((16384 * 255) / 32767));

    int16_t pair[4] = {100, 50, -2, -2};
    portula_downmix(pair, mono, 2);
    CHECK(mono[0] == 75);
    CHECK(mono[1] == -2);
    pair[0] = 1;
    pair[1] = 0;
    portula_downmix(pair, mono, 1);
    CHECK(mono[0] == 0);
    pair[0] = 32767;
    pair[1] = 32767;
    portula_downmix(pair, mono, 1);
    CHECK(mono[0] == 32767);

    portula_zero_pcm(pair, 2);
    CHECK(pair[0] == 0 && pair[1] == 0 && pair[2] == 0 && pair[3] == 0);
}

static void test_level_backlight_and_labels(void)
{
    CHECK(portula_clamp_level(-3, 8) == 0);
    CHECK(portula_clamp_level(4, 8) == 4);
    CHECK(portula_clamp_level(9, 8) == 8);
    CHECK(portula_step_level(4, 1, 8) == 5);
    CHECK(portula_step_level(8, 1, 8) == 8);
    CHECK(portula_step_level(0, -1, 8) == 0);
    CHECK(portula_step_level(0, 1, 0) == 0);
    CHECK(portula_cycle_backlight(PORTULA_BACKLIGHT_30S) == PORTULA_BACKLIGHT_60S);
    CHECK(portula_cycle_backlight(PORTULA_BACKLIGHT_60S) == PORTULA_BACKLIGHT_ALWAYS);
    CHECK(portula_cycle_backlight(PORTULA_BACKLIGHT_ALWAYS) == PORTULA_BACKLIGHT_30S);
    CHECK(portula_dim_after_us(PORTULA_BACKLIGHT_30S) == 30000000LL);
    CHECK(portula_dim_after_us(PORTULA_BACKLIGHT_60S) == 60000000LL);
    CHECK(portula_dim_after_us(PORTULA_BACKLIGHT_ALWAYS) == 0);
    CHECK(portula_dim_after_us(9) == 60000000LL);
    CHECK(strcmp(portula_backlight_name(PORTULA_BACKLIGHT_30S), "30 s") == 0);
    CHECK(strcmp(portula_backlight_name(PORTULA_BACKLIGHT_ALWAYS), "On") == 0);
    CHECK(strcmp(portula_backlight_name(PORTULA_BACKLIGHT_60S), "60 s") == 0);
    CHECK(strcmp(portula_link_name(0), "link down") == 0);
    CHECK(strcmp(portula_link_name(1), "link wait") == 0);
    CHECK(strcmp(portula_link_name(2), "link up") == 0);
    CHECK(strcmp(portula_rate_name(48000), "48 kHz") == 0);
    CHECK(strcmp(portula_rate_name(44100), "44.1 kHz") == 0);
    CHECK(strcmp(portula_rate_name(16000), "44.1 kHz") == 0);
    CHECK(portula_signal_bars(-40) == 4);
    CHECK(portula_signal_bars(-55) == 4);
    CHECK(portula_signal_bars(-56) == 3);
    CHECK(portula_signal_bars(-65) == 3);
    CHECK(portula_signal_bars(-75) == 2);
    CHECK(portula_signal_bars(-90) == 1);
}

static void test_navigation(void)
{
    portula_nav_t nav;
    memset(&nav, 0, sizeof(nav));
    nav.screen = PORTULA_SCREEN_HOME;

    CHECK(portula_nav_rows(PORTULA_SCREEN_HOME, 0) == 3);
    CHECK(portula_nav_rows(PORTULA_SCREEN_MENU, 0) == 3);
    CHECK(portula_nav_rows(PORTULA_SCREEN_SETTINGS, 0) == 2);
    CHECK(portula_nav_rows(PORTULA_SCREEN_DEVICES, 0) == 1);
    CHECK(portula_nav_rows(PORTULA_SCREEN_DEVICES, 3) == 6);
    CHECK(portula_device_row(0, 3) == PORTULA_DEV_SEARCH);
    CHECK(portula_device_row(2, 3) == PORTULA_DEV_PEER);
    CHECK(portula_device_row(4, 3) == PORTULA_DEV_FORGET);
    CHECK(portula_device_row(5, 3) == PORTULA_DEV_CLEAR);
    CHECK(portula_nav_rows(PORTULA_SCREEN_DIAG, 0) == 0);

    portula_nav_apply(&nav, PORTULA_ACTION_NEXT, false, 0, false);
    CHECK(nav.focus == 1);
    CHECK(nav.cmd == PORTULA_NAV_NONE);
    portula_nav_apply(&nav, PORTULA_ACTION_NEXT, false, 0, false);
    CHECK(nav.focus == 2);
    portula_nav_apply(&nav, PORTULA_ACTION_NEXT, false, 0, false);
    CHECK(nav.focus == 0);
    portula_nav_apply(&nav, PORTULA_ACTION_PREVIOUS, false, 0, false);
    CHECK(nav.focus == 0);
    CHECK(nav.cmd == PORTULA_NAV_NONE);

    nav.focus = 2;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.captured);
    CHECK(nav.screen == PORTULA_SCREEN_HOME);
    portula_nav_apply(&nav, PORTULA_ACTION_NEXT, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_LEVEL && nav.level_delta == 1);
    portula_nav_apply(&nav, PORTULA_ACTION_PREVIOUS, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_NONE);
    CHECK(nav.level_delta == 0);
    CHECK(nav.captured);
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_MUTE);
    CHECK(nav.captured);
    nav.playback = true;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_PLAY);
    CHECK(nav.captured);
    nav.playback = false;
    portula_nav_apply(&nav, PORTULA_ACTION_BACK, false, 0, false);
    CHECK(!nav.captured);
    CHECK(nav.cmd == PORTULA_NAV_NONE);

    nav.focus = 0;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_MENU && nav.focus == 0);
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_LINE_BT);
    CHECK(nav.screen == PORTULA_SCREEN_HOME && nav.focus == 0);

    nav.screen = PORTULA_SCREEN_MENU;
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_BT_JACK);
    CHECK(nav.screen == PORTULA_SCREEN_HOME && nav.focus == 0);

    nav.screen = PORTULA_SCREEN_MENU;
    nav.focus = 2;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_SETTINGS && nav.focus == 0);
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_BACKLIGHT);
    CHECK(nav.screen == PORTULA_SCREEN_SETTINGS);
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_DIAG);
    portula_nav_apply(&nav, PORTULA_ACTION_BACK, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_SETTINGS);
    portula_nav_apply(&nav, PORTULA_ACTION_BACK, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_HOME && nav.focus == 0);

    nav.screen = PORTULA_SCREEN_DEVICES;
    nav.focus = 0;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_INQUIRY);
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_CONNECT && nav.peer_index == 0);
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, true);
    CHECK(nav.cmd == PORTULA_NAV_DISCONNECT && nav.peer_index == 0);
    nav.focus = 5;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_NONE);

    nav.screen = PORTULA_SCREEN_DEVICES;
    nav.focus = 1;
    nav.peer_index = -1;
    portula_nav_apply(&nav, PORTULA_ACTION_NEXT, false, 2, false);
    CHECK(nav.focus == 2 && nav.peer_index == 1);
    nav.focus = 3;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_FORGET && nav.peer_index == 1);
    nav.focus = 4;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_CLEAR);
    nav.focus = 3;
    nav.peer_index = -1;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 2, false);
    CHECK(nav.cmd == PORTULA_NAV_NONE);

    nav.screen = PORTULA_SCREEN_HOME;
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_PREVIOUS, true, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_NONE);
    CHECK(nav.focus == 1);
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, true, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_PAIR_YES);
    CHECK(nav.screen == PORTULA_SCREEN_HOME);
    portula_nav_apply(&nav, PORTULA_ACTION_BACK, true, 0, false);
    CHECK(nav.cmd == PORTULA_NAV_PAIR_NO);

    memset(&nav, 0, sizeof(nav));
    nav.screen = PORTULA_SCREEN_HOME;
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_ACTIVATE, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_DEVICES);
    CHECK(nav.focus == 0);
    CHECK(nav.cmd == PORTULA_NAV_NONE);

    memset(&nav, 0, sizeof(nav));
    nav.screen = PORTULA_SCREEN_HOME;
    nav.focus = 1;
    portula_nav_apply(&nav, PORTULA_ACTION_BACK, false, 0, false);
    CHECK(nav.screen == PORTULA_SCREEN_HOME);
    CHECK(nav.focus == 1);
    CHECK(!nav.captured);
    CHECK(nav.cmd == PORTULA_NAV_NONE);
}

static portula_key_state_t key_of(portula_action_t action)
{
    portula_key_state_t key;
    memset(&key, 0, sizeof(key));
    key.action = action;
    return key;
}

static void test_keys(void)
{
    portula_key_state_t key = key_of(PORTULA_ACTION_ACTIVATE);
    portula_action_t emitted = 0;

    CHECK(portula_key_poll(&key, true, 1000, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, false, 1000 + PORTULA_LONG_US - 1, false, false, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_ACTIVATE);

    key = key_of(PORTULA_ACTION_ACTIVATE);
    CHECK(portula_key_poll(&key, true, 0, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, true, PORTULA_LONG_US, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, false, PORTULA_LONG_US + 10, false, false, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_ACTIVATE);

    CHECK(portula_face_action(0) == PORTULA_ACTION_BACK);
    CHECK(portula_face_action(1) == PORTULA_ACTION_NEXT);
    CHECK(portula_face_action(2) == PORTULA_ACTION_ACTIVATE);
    CHECK(portula_face_action(0) != PORTULA_ACTION_PREVIOUS);
    CHECK(portula_face_action(1) != PORTULA_ACTION_PREVIOUS);
    CHECK(portula_face_action(2) != PORTULA_ACTION_PREVIOUS);
    CHECK(portula_face_action(3) == 0);

    key = key_of(portula_face_action(0));
    CHECK(portula_key_poll(&key, true, 0, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, true, PORTULA_LONG_US + PORTULA_REPEAT_FIRST_US, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, false, PORTULA_LONG_US + PORTULA_REPEAT_FIRST_US, false, false, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_BACK);

    key = key_of(PORTULA_ACTION_NEXT);
    CHECK(portula_key_poll(&key, true, 0, false, true, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, true, PORTULA_REPEAT_FIRST_US, false, true, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_NEXT);
    CHECK(portula_key_poll(&key, true, PORTULA_REPEAT_FIRST_US + PORTULA_REPEAT_NEXT_US - 1, false, true, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, true, PORTULA_REPEAT_FIRST_US + PORTULA_REPEAT_NEXT_US, false, true, &emitted) == PORTULA_KEY_EMIT);
    CHECK(portula_key_poll(&key, true, PORTULA_LONG_US, false, true, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_NEXT);
    CHECK(portula_key_poll(&key, false, PORTULA_LONG_US, false, true, &emitted) == PORTULA_KEY_NONE);

    key = key_of(PORTULA_ACTION_ACTIVATE);
    CHECK(portula_key_poll(&key, true, 0, true, false, &emitted) == PORTULA_KEY_WAKE);
    CHECK(portula_key_poll(&key, false, 100, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, true, 200, false, false, &emitted) == PORTULA_KEY_NONE);
    CHECK(portula_key_poll(&key, false, 300, false, false, &emitted) == PORTULA_KEY_EMIT);
    CHECK(emitted == PORTULA_ACTION_ACTIVATE);
}

static void test_media(void)
{
    portula_media_t media;
    memset(&media, 0, sizeof(media));

    CHECK(portula_media_kick(&media, false, false) == PORTULA_MEDIA_IDLE);
    CHECK(!media.busy);
    CHECK(portula_media_kick(&media, true, true) == PORTULA_MEDIA_IDLE);
    CHECK(portula_media_kick(&media, true, false) == PORTULA_MEDIA_CHECK);
    CHECK(media.busy);

    CHECK(portula_media_on_ack(&media, true, false, PORTULA_MEDIA_CMD_CHECK, PORTULA_MEDIA_ACK_SUCCESS, 0) == PORTULA_MEDIA_START);
    CHECK(media.busy);
    CHECK(portula_media_poll(&media, true, false, 1000) == PORTULA_MEDIA_IDLE);

    CHECK(portula_media_on_ack(&media, true, false, PORTULA_MEDIA_CMD_START, 1, 1000) == PORTULA_MEDIA_IDLE);
    CHECK(!media.busy);
    CHECK(media.tries == 1);
    CHECK(media.due == 1000 + PORTULA_MEDIA_RETRY_US);
    CHECK(portula_media_poll(&media, true, false, media.due - 1) == PORTULA_MEDIA_IDLE);
    CHECK(portula_media_poll(&media, true, false, media.due) == PORTULA_MEDIA_CHECK);
    CHECK(media.busy);
    CHECK(media.due == 0);

    CHECK(portula_media_on_ack(&media, true, false, PORTULA_MEDIA_CMD_START, PORTULA_MEDIA_ACK_SUCCESS, 0) == PORTULA_MEDIA_IDLE);
    CHECK(media.tries == 0);

    portula_media_cancel(&media);
    for (int i = 0; i < PORTULA_MEDIA_RETRY_MAX; i++) {
        if (portula_media_fail_later(&media, true, false, 0) != PORTULA_MEDIA_IDLE) {
            media.tries = 0;
            break;
        }
    }
    CHECK(media.tries == PORTULA_MEDIA_RETRY_MAX);
    CHECK(portula_media_fail_later(&media, true, false, 0) == PORTULA_MEDIA_EXHAUSTED);
    CHECK(media.tries == PORTULA_MEDIA_RETRY_MAX);
    CHECK(portula_media_fail_later(&media, true, true, 0) == PORTULA_MEDIA_IDLE);

    CHECK(portula_media_on_ack(&media, false, false, PORTULA_MEDIA_CMD_CHECK, PORTULA_MEDIA_ACK_SUCCESS, 0) == PORTULA_MEDIA_IDLE);
    portula_media_cancel(&media);
    CHECK(portula_media_kick(&media, true, false) == PORTULA_MEDIA_CHECK);
    CHECK(portula_media_on_ack(&media, true, false, PORTULA_MEDIA_CMD_CHECK, 2, 50) == PORTULA_MEDIA_IDLE);
    CHECK(media.tries == 1);
    CHECK(media.due == 50 + PORTULA_MEDIA_RETRY_US);

    portula_media_cancel(&media);
    CHECK(portula_media_kick(&media, true, false) == PORTULA_MEDIA_CHECK);
    CHECK(portula_media_on_ack(&media, true, true, PORTULA_MEDIA_CMD_START, 1, 80) == PORTULA_MEDIA_IDLE);
    CHECK(!media.busy);
    CHECK(media.tries == 0);
    CHECK(media.due == 0);
    CHECK(portula_media_poll(&media, true, true, 80 + PORTULA_MEDIA_RETRY_US) == PORTULA_MEDIA_IDLE);
}

static void test_sbc_and_codec(void)
{
    portula_sbc_caps_t caps;
    portula_sbc_choice_t choice;
    portula_codec_write_t seq[16];
    int n;
    int dac = -1;
    int alc = -1;
    int lin = -1;
    int adc_power = 0;

    portula_sbc_local_caps(&caps);
    CHECK(caps.seid == 0);
    CHECK(caps.samp_freq == (PORTULA_SBC_SF_44 | PORTULA_SBC_SF_48));
    CHECK(caps.ch_mode == (PORTULA_SBC_CH_MONO | PORTULA_SBC_CH_DUAL | PORTULA_SBC_CH_STEREO | PORTULA_SBC_CH_JOINT));
    CHECK((caps.block_len & PORTULA_SBC_BLK_16) != 0);
    CHECK((caps.block_len & PORTULA_SBC_BLK_4) != 0);
    CHECK(caps.num_subbands == (PORTULA_SBC_SUB_4 | PORTULA_SBC_SUB_8));
    CHECK(caps.alloc_mthd == (PORTULA_SBC_ALLOC_SNR | PORTULA_SBC_ALLOC_LOUD));
    CHECK(caps.min_bitpool == 2);
    CHECK(caps.max_bitpool == 53);
    CHECK(portula_sbc_seid(0) == 0);
    CHECK(portula_sbc_seid(1) == 1);
    CHECK(portula_sbc_seid(2) == 2);

    portula_aac_caps_t aac_caps;
    portula_aac_choice_t aac;
    portula_aac_local_caps(&aac_caps, 0, false);
    CHECK(aac_caps.seid == 0);
    CHECK(aac_caps.obj_type == PORTULA_AAC_OBJ_4_LC);
    CHECK((aac_caps.obj_type & PORTULA_AAC_OBJ_2_LC) == 0);
    CHECK(aac_caps.samp_freq1 == PORTULA_AAC_SF1_44);
    CHECK(aac_caps.samp_freq2 == 0);
    portula_aac_local_caps(&aac_caps, 1, true);
    CHECK(aac_caps.seid == 1);
    CHECK(aac_caps.samp_freq1 == 0);
    CHECK(aac_caps.samp_freq2 == PORTULA_AAC_SF2_48);
    CHECK(aac_caps.ch == (PORTULA_AAC_CH_1 | PORTULA_AAC_CH_2));
    CHECK(aac_caps.vbr == 0);
    CHECK(portula_aac_bitrate_of(aac_caps.br1, aac_caps.br2, aac_caps.br3) == PORTULA_AAC_AIR_BITRATE);
    portula_aac_choose(&aac, true, PORTULA_AAC_OBJ_4_LC, PORTULA_AAC_SF1_44, 0, PORTULA_AAC_CH_2, 0x03, 0xe8, 0x00);
    CHECK(aac.ok);
    CHECK(aac.sample_hz == 44100);
    CHECK(!aac.mono);
    CHECK(aac.bitrate == PORTULA_AAC_AIR_BITRATE);
    CHECK(aac.frames == PORTULA_AAC_FRAME);
    portula_aac_choose(&aac, true, PORTULA_AAC_OBJ_4_LC, 0, PORTULA_AAC_SF2_48, PORTULA_AAC_CH_2, 0x01, 0xf4, 0x00);
    CHECK(aac.ok);
    CHECK(aac.sample_hz == 48000);
    CHECK(aac.bitrate == PORTULA_AAC_AIR_BITRATE);
    portula_aac_choose(&aac, true, PORTULA_AAC_OBJ_4_LC, PORTULA_AAC_SF1_44, 0, PORTULA_AAC_CH_1, 0x00, 0xea, 0x60);
    CHECK(aac.ok);
    CHECK(aac.mono);
    CHECK(aac.bitrate == 60000);
    portula_aac_choose(&aac, true, PORTULA_AAC_OBJ_2_LC, PORTULA_AAC_SF1_44, 0, PORTULA_AAC_CH_2, 0x01, 0xf4, 0x00);
    CHECK(aac.ok);
    portula_aac_choose(&aac, true, 0x10, PORTULA_AAC_SF1_44, 0, PORTULA_AAC_CH_2, 0x01, 0xf4, 0x00);
    CHECK(!aac.ok);
    portula_aac_choose(&aac, false, PORTULA_AAC_OBJ_4_LC, PORTULA_AAC_SF1_44, 0, PORTULA_AAC_CH_2, 0x01, 0xf4, 0x00);
    CHECK(!aac.ok);
    portula_aac_choose(&aac, true, PORTULA_AAC_OBJ_4_LC, 0, 0, PORTULA_AAC_CH_2, 0x01, 0xf4, 0x00);
    CHECK(!aac.ok);
    CHECK(portula_aac_air_bitrate(256000, 44100, true) == PORTULA_AAC_AIR_BITRATE);
    CHECK(portula_aac_air_bitrate(96000, 44100, true) == 114000);
    CHECK(portula_aac_air_bitrate(96000, 48000, true) == 118000);
    CHECK(portula_aac_air_bitrate(40000, 44100, false) == 57000);
    CHECK(portula_aac_air_bitrate(40000, 48000, false) == 59000);
    CHECK(portula_aac_air_bitrate(60000, 44100, false) == 60000);
    CHECK(portula_aac_air_bitrate(0, 44100, true) == PORTULA_AAC_AIR_BITRATE);
    CHECK(portula_aac_air_bitrate(120000, 44100, true) == 120000);
    CHECK(portula_aac_tx_limit(672) == 652);
    CHECK(portula_aac_tx_limit(20) == 0);
    CHECK(PORTULA_I2S_DMA_DESC * PORTULA_I2S_DMA_FRAMES >= PORTULA_AAC_FRAME * 2);
    CHECK(strcmp(portula_codec_name(PORTULA_CODEC_AAC), "AAC") == 0);
    CHECK(strcmp(portula_codec_name(PORTULA_CODEC_SBC), "SBC") == 0);
    CHECK(strcmp(portula_codec_name(9), "SBC") == 0);

    CHECK(portula_rate_from_sbc(false, PORTULA_SBC_SF_48) == 44100);
    CHECK(portula_rate_from_sbc(true, PORTULA_SBC_SF_48) == 48000);
    CHECK(portula_rate_from_sbc(true, PORTULA_SBC_SF_44) == 44100);
    CHECK(portula_rate_from_sbc(true, (uint8_t)(PORTULA_SBC_SF_44 | PORTULA_SBC_SF_48)) == 44100);
    CHECK(portula_sbc_blocks((uint8_t)(PORTULA_SBC_BLK_16 | PORTULA_SBC_BLK_4)) == 16);
    CHECK(portula_sbc_blocks(PORTULA_SBC_BLK_12) == 12);
    CHECK(portula_sbc_blocks(PORTULA_SBC_BLK_8) == 8);
    CHECK(portula_sbc_blocks(0) == 4);

    portula_sbc_choose(&choice, true, PORTULA_SBC_SF_48, PORTULA_SBC_CH_JOINT | PORTULA_SBC_CH_STEREO,
                       PORTULA_SBC_BLK_16, PORTULA_SBC_SUB_8, PORTULA_SBC_ALLOC_LOUD, 35);
    CHECK(choice.sample_hz == 48000);
    CHECK(choice.blocks == 16);
    CHECK(choice.subbands == 8);
    CHECK(choice.frames == 128);
    CHECK(choice.bitpool == 35);
    CHECK(choice.channel == PORTULA_SBC_MODE_JOINT);
    CHECK(!choice.mono);
    CHECK(choice.alloc == PORTULA_SBC_LOUDNESS);

    portula_sbc_choose(&choice, true, PORTULA_SBC_SF_44, PORTULA_SBC_CH_MONO,
                       PORTULA_SBC_BLK_8, PORTULA_SBC_SUB_4, PORTULA_SBC_ALLOC_SNR, 1);
    CHECK(choice.channel == PORTULA_SBC_MODE_MONO);
    CHECK(choice.mono);
    CHECK(choice.subbands == 4);
    CHECK(choice.alloc == PORTULA_SBC_SNR);
    CHECK(choice.bitpool == 35);
    CHECK(portula_sbc_air_bitpool(2, 53) == PORTULA_SBC_AIR_BITPOOL);
    CHECK(portula_sbc_air_bitpool(2, 32) == 32);
    CHECK(portula_sbc_air_bitpool(40, 53) == 40);
    CHECK(portula_sbc_air_bitpool(0, 0) == PORTULA_SBC_AIR_BITPOOL);
    portula_sbc_choose(&choice, true, PORTULA_SBC_SF_44, PORTULA_SBC_CH_DUAL,
                       PORTULA_SBC_BLK_4, PORTULA_SBC_SUB_8, PORTULA_SBC_ALLOC_LOUD | PORTULA_SBC_ALLOC_SNR, 53);
    CHECK(choice.channel == PORTULA_SBC_MODE_DUAL);
    CHECK(choice.bitpool == 53);
    CHECK(choice.alloc == PORTULA_SBC_LOUDNESS);
    portula_sbc_choose(&choice, true, PORTULA_SBC_SF_44, PORTULA_SBC_CH_STEREO,
                       PORTULA_SBC_BLK_12, PORTULA_SBC_SUB_8, PORTULA_SBC_ALLOC_LOUD, 54);
    CHECK(choice.bitpool == 35);
    CHECK(choice.channel == PORTULA_SBC_MODE_STEREO);

    CHECK(portula_gain_max() == 8);
    CHECK(portula_gain_clamp(9) == 8);
    CHECK(portula_pga_reg(4) == 0x44);
    CHECK(portula_pga_reg(0) == 0x00);
    CHECK(portula_pga_reg(8) == 0x88);
    CHECK(portula_pga_reg(30) == 0x88);
    CHECK(portula_adc_ctrl(false) == 0x00);
    CHECK(portula_adc_ctrl(true) == 0x04);
    CHECK(portula_es8388_adc_power() == 0x00);
    CHECK(portula_es8388_dig_hold() == 0xF3);
    CHECK(portula_es8388_dig_run() == 0x55);
    CHECK(portula_es8388_dac_run() == 0x00);
    CHECK(portula_es8388_dac_run() != portula_es8388_dig_run());
    CHECK(portula_es8388_same_lrck() == 0x80);
    CHECK(portula_es8388_levels_ready(0x00, 0x00));
    CHECK(!portula_es8388_levels_ready(0xFC, 0x30));
    CHECK(!portula_es8388_levels_ready(0x00, 0x30));
    CHECK(!portula_es8388_levels_ready(0xFC, 0x00));
    CHECK(portula_rate_ok(44100));
    CHECK(portula_rate_ok(48000));
    CHECK(!portula_rate_ok(16000));
    CHECK(!portula_rate_ok(0));

    n = portula_es8388_writes(4, true, seq, 16);
    CHECK(n == 16);
    CHECK(portula_es8388_writes(4, false, seq, 15) == -1);
    CHECK(seq[0].reg == 0x00 && seq[0].val == 0x80 && seq[0].delay_ms == 5);
    CHECK(seq[1].reg == 0x00 && seq[1].val == 0x17 && seq[1].delay_ms == 50);
    for (int i = 0; i < n; i++) {
        if (seq[i].reg == 0x02) {
            CHECK(seq[i].val == portula_es8388_dig_hold());
        }
        if (seq[i].reg == 0x04) {
            dac = seq[i].val;
        }
        if (seq[i].reg == 0x12) {
            alc = seq[i].val;
        }
        if (seq[i].reg == 0x0A) {
            lin = seq[i].val;
        }
        if (seq[i].reg == 0x03) {
            adc_power++;
        }
        if (seq[i].reg == 0x09) {
            CHECK(seq[i].val == 0x44);
        }
        if (seq[i].reg == 0x0F) {
            CHECK(seq[i].val == 0x04);
        }
        if (seq[i].reg == 0x0C) {
            CHECK(seq[i].val == 0x0C);
        }
        if (seq[i].reg == 0x0D) {
            CHECK(seq[i].val == 0x02);
        }
    }
    CHECK(dac == 0xC0);
    CHECK(alc == 0x00);
    CHECK(lin == 0x00);
    CHECK(adc_power == 0);
    n = portula_es8388_writes(4, false, seq, 16);
    CHECK(n == 16);
    CHECK(seq[15].reg == 0x0F && seq[15].val == 0x00);

    CHECK(portula_dac_vol(8) == 0x00);
    CHECK(portula_dac_vol(4) == 0x30);
    CHECK(portula_dac_vol(0) == 0x60);
    CHECK(portula_dac_vol(30) == 0x00);
    CHECK(portula_dac_silence() == 0xC0);
    CHECK(portula_es8388_hp_power(false) == 0x0C);
    CHECK(portula_es8388_hp_power(true) == 0x30);
    n = portula_es8388_play_writes(false, 4, seq, 15);
    CHECK(n == 15);
    CHECK(portula_es8388_play_writes(false, 4, seq, 14) == -1);
    CHECK(seq[6].reg == 0x04 && seq[6].val == 0x0C);
    CHECK(seq[7].reg == 0x17 && seq[7].val == 0x18);
    CHECK(seq[8].reg == 0x18 && seq[8].val == 0x02);
    CHECK(seq[9].reg == 0x1A && seq[9].val == 0x30);
    CHECK(seq[10].reg == 0x1B && seq[10].val == 0x30);
    CHECK(seq[11].reg == 0x27 && seq[11].val == 0xB8);
    CHECK(seq[12].reg == 0x2A && seq[12].val == 0xB8);
    CHECK(seq[13].reg == 0x30 && seq[13].val == 0x1E);
    CHECK(seq[14].reg == 0x31 && seq[14].val == 0x1E);
    n = portula_es8388_play_writes(true, 8, seq, 15);
    CHECK(n == 15);
    CHECK(seq[6].val == 0x30);
    CHECK(seq[9].val == 0x00);
    CHECK(seq[13].reg == 0x2E && seq[13].val == 0x1E);
    CHECK(seq[14].reg == 0x2F && seq[14].val == 0x1E);
}

static void test_panel_and_font(void)
{
    int x = -4;
    int y = 10;
    int w = 20;
    int h = 8;
    const uint8_t *glyph;
    const uint8_t *space;
    const uint8_t expect_a[8] = {0x0C, 0x1E, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x00};

    CHECK(portula_clip_rect(&x, &y, &w, &h));
    CHECK(x == 0 && w == 16 && y == 10 && h == 8);
    x = 310;
    y = 230;
    w = 40;
    h = 40;
    CHECK(portula_clip_rect(&x, &y, &w, &h));
    CHECK(w == 10 && h == 10);
    w = 0;
    CHECK(!portula_clip_rect(&x, &y, &w, &h));
    x = 0;
    y = 0;
    w = PORTULA_PANEL_W;
    h = PORTULA_PANEL_H;
    CHECK(portula_clip_rect(&x, &y, &w, &h));
    CHECK(w == PORTULA_PANEL_W && h == PORTULA_PANEL_H);

    CHECK(portula_swap16(PORTULA_COL_BG) == 0xA210);
    CHECK(portula_swap16(portula_swap16(PORTULA_COL_TEXT)) == PORTULA_COL_TEXT);
    CHECK(PORTULA_COL_SURFACE == 0x1905);
    CHECK(PORTULA_COL_DIVIDER == 0x29A8);
    CHECK(PORTULA_COL_SECOND == 0x8CB4);
    CHECK(PORTULA_COL_ACCENT == 0x0619);
    CHECK(PORTULA_COL_WARN == 0xEAAA);
    CHECK(portula_backlight_duty(true) == 255);
    CHECK(portula_backlight_duty(false) == 16);

    CHECK(PORTULA_PANEL_W * PORTULA_PANEL_H * 2 > PORTULA_SCRATCH_BYTES);
    CHECK(portula_scratch_rows(PORTULA_PANEL_W) == PORTULA_SCRATCH_BYTES / (PORTULA_PANEL_W * 2));
    CHECK(portula_scratch_rows(PORTULA_PANEL_W) < PORTULA_PANEL_H);
    CHECK(portula_scratch_rows(PORTULA_PANEL_W) >= 1);
    CHECK(portula_scratch_rows(0) == 0);
    CHECK(portula_scratch_rows(PORTULA_SCRATCH_BYTES) == 0);

    space = portula_font_glyph(' ');
    CHECK(space != NULL);
    CHECK(memcmp(space, (uint8_t[8]){0}, 8) == 0);
    glyph = portula_font_glyph('A');
    CHECK(memcmp(glyph, expect_a, 8) == 0);
    CHECK((glyph[0] & 0x01) == 0);
    CHECK((glyph[0] & 0x04) != 0);
    CHECK(portula_font_glyph(31) == portula_font_glyph(' ') || memcmp(portula_font_glyph(31), space, 8) == 0);
    CHECK(memcmp(portula_font_glyph(127), space, 8) == 0);
    CHECK(memcmp(portula_font_glyph('A'), portula_font_glyph('B'), 8) != 0);
    CHECK(portula_font_glyph('~') != NULL);
}

static int file_has_line(const char *path, const char *exact)
{
    FILE *file = fopen(path, "r");
    char line[256];
    if (file == NULL) {
        fprintf(stderr, "FAIL open %s\n", path);
        return 0;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
            line[--n] = '\0';
        }
        if (strcmp(line, exact) == 0) {
            fclose(file);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

static int source_uses(const char *path, const char *token, int call)
{
    FILE *file = fopen(path, "r");
    char line[512];
    size_t len;
    if (file == NULL) {
        fprintf(stderr, "FAIL open %s\n", path);
        return 0;
    }
    len = strlen(token);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *p = line;
        char *hit;
        char next;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0' || *p == '\n' || *p == '/' || *p == '*') {
            continue;
        }
        hit = strstr(p, token);
        if (hit == NULL) {
            continue;
        }
        next = hit[len];
        if (call) {
            if (next == '(') {
                fclose(file);
                return 1;
            }
        } else if (!((next >= '0' && next <= '9') || (next >= 'A' && next <= 'Z') || (next >= 'a' && next <= 'z') || next == '_')) {
            fclose(file);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

static void post_sim(int *ctrl, int *found, int *reported, uint8_t kind)
{
    int *slot = portula_bt_uses_discovery_queue(kind) ? found : ctrl;
    int cap = portula_bt_uses_discovery_queue(kind) ? PORTULA_FOUND_QUEUE_LEN : PORTULA_CTRL_QUEUE_LEN;
    if (*slot < cap) {
        (*slot)++;
        return;
    }
    if (portula_bt_drop_is_reported(kind)) {
        (*reported)++;
    }
}

static void test_guards(void)
{
    bool stop = true;
    int ctrl = 0;
    int found = 0;
    int reported = 0;

    CHECK(portula_a2d_init_ok(PORTULA_A2D_INIT_SUCCESS));
    CHECK(!portula_a2d_init_ok(PORTULA_A2D_DEINIT_SUCCESS));
    CHECK(!portula_a2d_init_ok(2));
    CHECK(portula_sep_reg_ok(PORTULA_SEP_REG_SUCCESS));
    CHECK(!portula_sep_reg_ok(PORTULA_SEP_REG_FAIL));
    CHECK(!portula_sep_reg_ok(2));
    CHECK(!portula_sep_reg_ok(3));

    CHECK(!portula_encoder_stop_result(true, &stop));
    CHECK(stop);
    stop = false;
    CHECK(!portula_encoder_stop_result(true, &stop));
    CHECK(stop);
    stop = true;
    CHECK(portula_encoder_stop_result(false, &stop));
    CHECK(!stop);

    for (int i = 0; i < PORTULA_FOUND_QUEUE_LEN + 4; i++) {
        post_sim(&ctrl, &found, &reported, PORTULA_BT_FOUND);
    }
    post_sim(&ctrl, &found, &reported, PORTULA_BT_CONN);
    CHECK(found == PORTULA_FOUND_QUEUE_LEN);
    CHECK(ctrl == 1);
    CHECK(reported == 0);
    while (ctrl < PORTULA_CTRL_QUEUE_LEN) {
        post_sim(&ctrl, &found, &reported, PORTULA_BT_AUDIO);
    }
    post_sim(&ctrl, &found, &reported, PORTULA_BT_MEDIA_ACK);
    post_sim(&ctrl, &found, &reported, PORTULA_BT_FOUND);
    CHECK(ctrl == PORTULA_CTRL_QUEUE_LEN);
    CHECK(found == PORTULA_FOUND_QUEUE_LEN);
    CHECK(reported == 1);

    CHECK(source_uses("bridge/portula_a2dp.c", "portula_cfm_for_selected", 1));
    CHECK(source_uses("bridge/portula_a2dp.c", "portula_accept_legacy_pin", 1));
    CHECK(source_uses("bridge/portula_a2dp.c", "portula_accept_passkey", 1));
    CHECK(source_uses("bridge/portula_a2dp.c", "portula_a2d_init_ok", 1));
    CHECK(source_uses("bridge/portula_a2dp.c", "portula_sep_reg_ok", 1));
    CHECK(source_uses("bridge/portula_a2dp.c", "portula_encoder_stop_result", 1));
    CHECK(source_uses("bridge/portula_bridge.c", "portula_accept_wanted", 1));
    CHECK(source_uses("bridge/portula_bridge.c", "portula_bt_drop_is_reported", 1));
    CHECK(source_uses("bridge/portula_bridge.c", "portula_media_on_ack", 1));
    CHECK(source_uses("bridge/portula_bridge.c", "PORTULA_CTRL_QUEUE_LEN", 0));
    CHECK(source_uses("bridge/portula_bridge.c", "PORTULA_FOUND_QUEUE_LEN", 0));
}

static void test_a1s_clock_pick(void)
{
    CHECK(portula_a1s_master_result(30654, 0, 0) == PORTULA_A1S_MASTER_GPIO27);
    CHECK(portula_a1s_master_result(PORTULA_A1S_EDGE_MIN, PORTULA_A1S_EDGE_MIN - 1, 0) == PORTULA_A1S_MASTER_GPIO27);
    CHECK(portula_a1s_master_result(0, 40000, 0) == PORTULA_A1S_MASTER_GPIO5);
    CHECK(portula_a1s_master_result(0, 0, 0) == PORTULA_A1S_MASTER_STILL);
    CHECK(portula_a1s_master_result(PORTULA_A1S_EDGE_MIN - 1, PORTULA_A1S_EDGE_MIN - 1, PORTULA_A1S_EDGE_MIN - 1) ==
          PORTULA_A1S_MASTER_STILL);
    CHECK(portula_a1s_master_result(PORTULA_A1S_EDGE_MIN, PORTULA_A1S_EDGE_MIN, 0) == PORTULA_A1S_MASTER_UNSPLIT);
    CHECK(portula_a1s_master_result(0, 0, PORTULA_A1S_EDGE_MIN) == PORTULA_A1S_MASTER_UNSPLIT);
    CHECK(portula_a1s_clock_running(PORTULA_A1S_EDGE_MIN));
    CHECK(!portula_a1s_clock_running(PORTULA_A1S_EDGE_MIN - 1));
    CHECK(portula_a1s_asdout_result(PORTULA_A1S_EDGE_MIN, PORTULA_A1S_EDGE_MIN, PORTULA_A1S_EDGE_MIN) ==
          PORTULA_A1S_ASDOUT_TOGGLE);
    CHECK(portula_a1s_asdout_result(0, PORTULA_A1S_EDGE_MIN, PORTULA_A1S_EDGE_MIN) == PORTULA_A1S_ASDOUT_STILL);
    CHECK(portula_a1s_asdout_result(0, 0, PORTULA_A1S_EDGE_MIN) == PORTULA_A1S_ASDOUT_NO_CLOCK);

    CHECK(portula_a1s_capture_moving(true, 0, 768, PORTULA_A1S_CHANGE_MIN, 0, PORTULA_A1S_SPAN_MIN + 1));
    CHECK(!portula_a1s_capture_moving(true, 0, 768, PORTULA_A1S_CHANGE_MIN - 1, 0, 100));
    CHECK(!portula_a1s_capture_moving(true, 0, 768, 100, 0, PORTULA_A1S_SPAN_MIN));
    CHECK(!portula_a1s_capture_moving(false, 0, 768, 100, 0, 100));
    CHECK(!portula_a1s_capture_moving(true, 1, 768, 100, 0, 100));
    CHECK(portula_a1s_capture_exact_zero(768, 0, 0, 0));
    CHECK(!portula_a1s_capture_exact_zero(768, 0, 0, 1));
    CHECK(!portula_a1s_capture_exact_zero(0, 0, 0, 0));
}

static void test_tree_locks(void)
{
    CHECK(portula_nvs_erase_before_retry(PORTULA_NVS_NO_FREE_PAGES));
    CHECK(portula_nvs_erase_before_retry(PORTULA_NVS_NEW_VERSION));
    CHECK(!portula_nvs_erase_before_retry(0));
    CHECK(!portula_nvs_erase_before_retry(0x1102));
    CHECK(!portula_nvs_erase_before_retry(0x110c));
    CHECK(portula_gpio_ok(0));
    CHECK(portula_gpio_ok(39));
    CHECK(!portula_gpio_ok(-1));
    CHECK(!portula_gpio_ok(40));

    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_IDF_TARGET=\"esp32\""));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_BT_A2DP_USE_EXTERNAL_CODEC=y"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_AUDIO_ENCODER_SBC_SUPPORT=y"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_AUDIO_ENCODER_AAC_SUPPORT=y"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_BT_A2DP_CODEC_AAC_ENABLED=y"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_AUDIO_DECODER_AAC_SUPPORT=y"));
    CHECK(file_has_line("sdkconfig.defaults", "CONFIG_AUDIO_DECODER_SBC_SUPPORT=y"));
    CHECK(file_has_line("sdkconfig.defaults", "# CONFIG_AUDIO_DECODER_MP3_SUPPORT is not set"));
    CHECK(file_has_line("bridge/portula_a2dp.c", "        err = esp_a2d_sink_register_stream_endpoint(seid, mcc);"));
    CHECK(file_has_line("bridge/portula_codec.c", "        release_digital(portula_es8388_dig_run());"));
    CHECK(file_has_line("bridge/portula_codec.c", "    if (!release_digital(portula_es8388_dac_run())) {"));
    CHECK(file_has_line("bridge/portula_sink.c", "#define PORTULA_DECODER_STACK 20480"));
    CHECK(file_has_line("bridge/portula_a2dp.c", "    err = esp_avrc_ct_send_passthrough_cmd(tl, key, ESP_AVRC_PT_CMD_STATE_PRESSED);"));
    CHECK(!file_has_line("bridge/portula_a2dp.c", "    esp_avrc_ct_send_passthrough_cmd(tl, key, ESP_AVRC_PT_CMD_STATE_RELEASED);"));
    CHECK(file_has_line("sdkconfig.defaults", "# CONFIG_PORTULA_AAC_HEAP_PROBE is not set"));
    CHECK(!file_has_line("sdkconfig.defaults", "CONFIG_PORTULA_AAC_HEAP_PROBE=y"));
    CHECK(file_has_line("probe/sdkconfig.aac-heap", "CONFIG_PORTULA_AAC_HEAP_PROBE=y"));
    CHECK(file_has_line("probe/sdkconfig.aac-heap", "CONFIG_AUDIO_ENCODER_AAC_SUPPORT=y"));
    CHECK(!file_has_line("probe/sdkconfig.aac-heap", "CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y"));
    CHECK(!file_has_line("sdkconfig.defaults", "CONFIG_IDF_TARGET=\"esp32s3\""));
    CHECK(!file_has_line("sdkconfig.defaults", "CONFIG_PORTULA_BOARD_A1S=y"));
    CHECK(!file_has_line("sdkconfig.defaults", "CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y"));
    CHECK(file_has_line("boards/core-basic/sdkconfig.defaults", "CONFIG_PORTULA_BOARD_CORE_BASIC=y"));
    CHECK(file_has_line("boards/core-basic/sdkconfig.defaults", "CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y"));
    CHECK(!file_has_line("boards/core-basic/sdkconfig.defaults", "CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y"));
    CHECK(file_has_line("boards/audio-kit/sdkconfig.defaults", "CONFIG_PORTULA_BOARD_A1S=y"));
    CHECK(file_has_line("boards/audio-kit/sdkconfig.defaults", "CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y"));
    CHECK(!file_has_line("boards/audio-kit/sdkconfig.defaults", "CONFIG_PORTULA_BOARD_CORE_BASIC=y"));
    CHECK(file_has_line("test/run", "board_build core-basic"));
    CHECK(file_has_line("test/run", "board_build audio-kit"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 36 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 19 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 18 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 23 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 22 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 13 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 5 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 21 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 33 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 32 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 0x10 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 0 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 27 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 25 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 26 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("main/Kconfig.projbuild", "    default 35 if PORTULA_BOARD_A1S"));
    CHECK(file_has_line("ui/portula_panel.c", "    const uint8_t madctl = 0x28;"));
    CHECK(file_has_line("ui/portula_panel.c", "    const uint8_t madctl = 0x08;"));
    CHECK(file_has_line("ui/portula_panel.c", "        cmd(0x01, NULL, 0);"));
    CHECK(file_has_line("ui/portula_panel.c", "        gpio_set_level((gpio_num_t)s_bl, full ? 1 : 0);"));
}

int main(void)
{
    test_names_and_addresses();
    test_inquiry_and_pairing();
    test_peers();
    test_pcm();
    test_level_backlight_and_labels();
    test_navigation();
    test_keys();
    test_media();
    test_sbc_and_codec();
    test_panel_and_font();
    test_guards();
    test_a1s_clock_pick();
    test_tree_locks();
    printf("portula tests: %d passed, %d failed\n", s_passed, s_failed);
    return s_failed == 0 ? 0 : 1;
}
