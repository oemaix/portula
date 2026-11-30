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

#include "portula_ui.h"

#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "portula_bridge.h"
#include "portula_input.h"
#include "portula_logic.h"
#include "portula_panel.h"

static const char *TAG = "portula-ui";

#define COL_BG PORTULA_COL_BG
#define COL_SURFACE PORTULA_COL_SURFACE
#define COL_DIVIDER PORTULA_COL_DIVIDER
#define COL_TEXT PORTULA_COL_TEXT
#define COL_SECOND PORTULA_COL_SECOND
#define COL_ACCENT PORTULA_COL_ACCENT

static uint16_t s_accent = PORTULA_COL_ACCENT;

static void use_accent(const portula_snapshot_t *snap)
{
    s_accent = (snap != NULL && snap->mode == PORTULA_MODE_BT_JACK) ? PORTULA_COL_JACK : PORTULA_COL_ACCENT;
}
#define COL_WARN PORTULA_COL_WARN

#define SCREEN_W 320
#define STATUS_H 28
#define SOFT_Y 204

static QueueHandle_t s_actions;
static volatile bool s_wake;
static portula_screen_t s_screen;
static int s_focus;
static bool s_captured;
static bool s_dim;
static int64_t s_active_us;
static portula_snapshot_t s_shown;
static bool s_painted;
static int s_forget_peer = -1;

static void on_action(portula_action_t action, void *ctx)
{
    (void)ctx;
    if (s_actions != NULL) {
        xQueueSend(s_actions, &action, 0);
    }
}

static void on_wake(void *ctx)
{
    (void)ctx;
    s_wake = true;
}

static void apply_action(portula_action_t action)
{
    portula_snapshot_t live;
    portula_peer_view_t shown[PORTULA_PEER_MAX];
    portula_nav_t nav;
    bool focused_connected = false;
    int n = 0;

    s_active_us = esp_timer_get_time();
    portula_bridge_copy_snapshot(&live);
    if (s_screen == PORTULA_SCREEN_DEVICES) {
        n = portula_bridge_copy_peers(shown, PORTULA_PEER_MAX);
        if (s_focus > 0 && s_focus - 1 < n) {
            focused_connected = shown[s_focus - 1].connected;
        }
    }
    nav.screen = s_screen;
    nav.focus = s_focus;
    nav.captured = s_captured;
    nav.peer_index = s_forget_peer;
    nav.playback = live.mode == PORTULA_MODE_BT_JACK;
    portula_nav_apply(&nav, action, live.pairing, n, focused_connected);
    s_forget_peer = nav.peer_index;
    s_screen = nav.screen;
    s_focus = nav.focus;
    s_captured = nav.captured;
    portula_input_set_level_captured(s_captured);

    switch (nav.cmd) {
    case PORTULA_NAV_PAIR_YES:
        portula_bridge_pairing_reply(true);
        break;
    case PORTULA_NAV_PAIR_NO:
        portula_bridge_pairing_reply(false);
        break;
    case PORTULA_NAV_LEVEL:
        portula_bridge_level_step(nav.level_delta);
        break;
    case PORTULA_NAV_MUTE:
        portula_bridge_mute_toggle();
        break;
    case PORTULA_NAV_PLAY:
        portula_bridge_play_toggle();
        break;
    case PORTULA_NAV_LINE_BT:
        portula_bridge_select_mode(PORTULA_MODE_LINE_BT);
        break;
    case PORTULA_NAV_BT_JACK:
        portula_bridge_select_mode(PORTULA_MODE_BT_JACK);
        break;
    case PORTULA_NAV_BACKLIGHT:
        portula_bridge_cycle_backlight();
        s_dim = false;
        portula_input_set_dimmed(false);
        portula_panel_backlight(true);
        s_active_us = esp_timer_get_time();
        break;
    case PORTULA_NAV_INQUIRY:
        portula_bridge_inquiry();
        break;
    case PORTULA_NAV_CONNECT:
        if (nav.peer_index >= 0 && nav.peer_index < n) {
            portula_bridge_connect(shown[nav.peer_index].addr);
        }
        break;
    case PORTULA_NAV_DISCONNECT:
        portula_bridge_disconnect();
        break;
    case PORTULA_NAV_FORGET:
        if (nav.peer_index >= 0 && nav.peer_index < n) {
            portula_bridge_forget(shown[nav.peer_index].addr);
        }
        break;
    case PORTULA_NAV_CLEAR:
        portula_bridge_clear_devices();
        s_forget_peer = -1;
        break;
    default:
        break;
    }
}

static void outline(int x, int y, int w, int h, uint16_t color)
{
    portula_panel_fill(x, y, w, 1, color);
    portula_panel_fill(x, y + h - 1, w, 1, color);
    portula_panel_fill(x, y, 1, h, color);
    portula_panel_fill(x + w - 1, y, 1, h, color);
}

static void text_at(int x, int y, int max_w, const char *text, uint16_t fg, uint16_t bg)
{
    portula_panel_text(x, y, max_w, text, fg, bg);
}

static const char *backlight_name(uint8_t value)
{
    return portula_backlight_name(value);
}

static const char *link_name(portula_link_t link)
{
    return portula_link_name((int)link);
}

static const char *rate_name(uint32_t hz)
{
    return portula_rate_name(hz);
}

static void mark_left(int cx, int cy, uint16_t color)
{
    const int h = 6;
    const int w = 12;
    int right = cx + w / 2;
    for (int dy = -h; dy <= h; dy++) {
        int dist = dy < 0 ? -dy : dy;
        int span = w * (h - dist) / h;
        if (span < 1) {
            span = 1;
        }
        portula_panel_fill(right - span, cy + dy, span, 1, color);
    }
}

static void mark_down(int cx, int cy, uint16_t color)
{
    const int h = 12;
    const int w = 13;
    int top = cy - h / 2;
    for (int row = 0; row < h; row++) {
        int span = w * (h - 1 - row) / (h - 1);
        if (span < 1) {
            span = 1;
        }
        portula_panel_fill(cx - span / 2, top + row, span, 1, color);
    }
}

static void mark_circle(int cx, int cy, uint16_t color)
{
    const int r = 6;
    for (int dy = -r; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r) {
            dx++;
        }
        portula_panel_fill(cx - dx, cy + dy, dx * 2 + 1, 1, color);
    }
}

static void paint_soft_keys(void)
{
    int cy = SOFT_Y + 18;
    portula_panel_fill(0, SOFT_Y, SCREEN_W, 36, COL_BG);
    portula_panel_fill(0, SOFT_Y, SCREEN_W, 1, COL_DIVIDER);
    portula_panel_fill(106, SOFT_Y, 1, 36, COL_DIVIDER);
    portula_panel_fill(213, SOFT_Y, 1, 36, COL_DIVIDER);
    mark_left(53, cy, COL_TEXT);
    mark_down(160, cy, COL_TEXT);
    mark_circle(267, cy, COL_TEXT);
}

static void paint_status(const portula_snapshot_t *snap)
{
    bool jack = snap->mode == PORTULA_MODE_BT_JACK;
    use_accent(snap);
    portula_panel_fill(0, 0, SCREEN_W, STATUS_H, COL_BG);
    portula_panel_fill(4, 6, 72, 16, s_accent);
    text_at(8, 10, 64, jack ? "BT Jack" : "Line BT", COL_BG, s_accent);
    int x = SCREEN_W - 8;
    if (snap->battery_known) {
        x -= 22;
        portula_panel_fill(x, 9, 16, 10, COL_DIVIDER);
        portula_panel_fill(x + 16, 12, 2, 4, COL_DIVIDER);
        uint16_t seg = snap->battery_step <= 1 ? COL_WARN : COL_TEXT;
        for (uint8_t i = 0; i < 4 && i < snap->battery_step; i++) {
            portula_panel_fill(x + 2 + i * 4, 11, 3, 6, seg);
        }
    }
    if (snap->jack != PORTULA_JACK_UNKNOWN) {
        x -= 16;
        uint16_t color = snap->jack == PORTULA_JACK_ABSENT ? COL_WARN : COL_TEXT;
        outline(x, 8, 12, 12, color);
    }
    if (snap->link != PORTULA_LINK_DOWN) {
        x -= 14;
        uint16_t color = snap->link == PORTULA_LINK_UP ? s_accent : COL_SECOND;
        portula_panel_fill(x + 3, 10, 6, 6, color);
    }
    portula_panel_fill(0, STATUS_H - 1, SCREEN_W, 1, COL_DIVIDER);
}

static void home_stop(int index, int *y, int *h)
{
    static const int ys[3] = {32, 76, 160};
    static const int hs[3] = {40, 44, 36};
    *y = ys[index];
    *h = hs[index];
}

static void paint_home_edge(int index, bool focused)
{
    int y = 0;
    int h = 0;
    home_stop(index, &y, &h);
    outline(4, y, 312, h, focused ? s_accent : COL_DIVIDER);
    if (index == 2) {
        /* The second stroke sits on the inside edge, so a capture is two solid pixels. */
        uint16_t inner = (focused && s_captured) ? s_accent : COL_SURFACE;
        outline(5, y + 1, 310, h - 2, inner);
    }
}

static void paint_home(const portula_snapshot_t *snap)
{
    char line[PORTULA_LABEL_LEN];
    const int xs = 4;
    const int ws = 312;
    bool jack = snap->mode == PORTULA_MODE_BT_JACK;
    use_accent(snap);

    for (int i = 0; i < 3; i++) {
        int y = 0;
        int h = 0;
        home_stop(i, &y, &h);
        portula_panel_fill(xs, y, ws, h, COL_SURFACE);
        paint_home_edge(i, s_focus == i);
    }
    text_at(12, 40, 280, jack ? "Bluetooth > Jack" : "Jack > Bluetooth", s_accent, COL_SURFACE);
    snprintf(line, sizeof(line), "%s  %s  %s", portula_codec_name(snap->codec), rate_name(snap->sample_hz),
             link_name(snap->link));
    text_at(12, 54, 280, line, COL_TEXT, COL_SURFACE);

    text_at(12, 90, 280, snap->label[0] != '\0' ? snap->label : (jack ? "No phone" : "No sink"), COL_TEXT, COL_SURFACE);

    portula_panel_fill(4, 124, 312, 32, COL_BG);

    int inner = 240;
    int fill = 0;
    if (snap->level_known && snap->level_max > 0) {
        fill = (snap->level_step * inner) / snap->level_max;
    }
    portula_panel_fill(12, 168, inner, 10, COL_DIVIDER);
    if (fill > 0) {
        portula_panel_fill(12, 168, fill, 10, (!jack && snap->muted) ? COL_WARN : s_accent);
    }
    if (!snap->level_known) {
        text_at(12, 182, 200, "No codec", COL_SECOND, COL_SURFACE);
    } else if (!jack && snap->muted) {
        text_at(12, 182, 80, "Mute", COL_WARN, COL_SURFACE);
    }
}

static void paint_row(int y, int h, bool focused, bool marked, const char *text, const char *extra)
{
    portula_panel_fill(4, y, 312, h, COL_SURFACE);
    outline(4, y, 312, h, focused ? s_accent : COL_DIVIDER);
    if (marked) {
        portula_panel_fill(6, y + 4, 4, h - 8, s_accent);
    }
    text_at(16, y + (h - 8) / 2, extra != NULL ? 180 : 280, text, COL_TEXT, COL_SURFACE);
    if (extra != NULL) {
        int width = (int)strlen(extra) * 8;
        text_at(300 - width, y + (h - 8) / 2, 120, extra, COL_SECOND, COL_SURFACE);
    }
}

static int signal_bars(int8_t rssi)
{
    return portula_signal_bars(rssi);
}

static int list_rows_now(void)
{
    if (s_screen == PORTULA_SCREEN_MENU || s_screen == PORTULA_SCREEN_SETTINGS) {
        return portula_nav_rows(s_screen, 0);
    }
    if (s_screen == PORTULA_SCREEN_DEVICES) {
        return portula_nav_rows(PORTULA_SCREEN_DEVICES, portula_bridge_copy_peers(NULL, 0));
    }
    return 0;
}

static int list_first(int focus)
{
    return focus >= 4 ? focus - 3 : 0;
}

static void paint_list_index(const portula_snapshot_t *snap, int index, int rows, int first)
{
    int slot = index - first;
    if (index < 0 || index >= rows || slot < 0 || slot >= 4) {
        return;
    }
    use_accent(snap);
    int y = 48 + slot * 36;
    portula_peer_view_t peers[PORTULA_PEER_MAX];
    int peers_n = 0;
    if (s_screen == PORTULA_SCREEN_DEVICES) {
        peers_n = portula_bridge_copy_peers(peers, PORTULA_PEER_MAX);
    }
    bool marked = false;
    const char *text = "";
    const char *extra = NULL;
    char name[PORTULA_LABEL_LEN];
    name[0] = '\0';
    if (s_screen == PORTULA_SCREEN_MENU) {
        if (index == 0) {
            text = "Line to Bluetooth";
            marked = snap->mode == PORTULA_MODE_LINE_BT;
        } else if (index == 1) {
            text = "Bluetooth to the jack";
            marked = snap->mode == PORTULA_MODE_BT_JACK;
        } else {
            text = "Settings";
        }
    } else if (s_screen == PORTULA_SCREEN_SETTINGS) {
        if (index == 0) {
            text = "Backlight";
            extra = backlight_name(snap->backlight);
        } else {
            text = "Diagnostics";
        }
    } else if (index == 0) {
        text = snap->discovering ? "Searching" : "Search";
    } else if (index - 1 < peers_n) {
        const portula_peer_view_t *peer = &peers[index - 1];
        snprintf(name, sizeof(name), "%s", peer->name);
        text = name;
        if (peer->connected) {
            extra = "Up";
        }
        paint_row(y, 32, index == s_focus, marked, text, extra);
        if (peer->rssi_known) {
            int bars = signal_bars(peer->rssi);
            for (int b = 0; b < bars; b++) {
                portula_panel_fill(250 + b * 5, y + 20 - b * 3, 3, 4 + b * 3, COL_SECOND);
            }
        }
        return;
    } else if (portula_device_row(index, peers_n) == PORTULA_DEV_FORGET) {
        text = "Forget";
        if (s_forget_peer >= 0 && s_forget_peer < peers_n) {
            extra = peers[s_forget_peer].name;
        }
    } else if (portula_device_row(index, peers_n) == PORTULA_DEV_CLEAR) {
        text = "Clear all";
    }
    paint_row(y, 32, index == s_focus, marked, text, extra);
}

static void paint_list_slots(const portula_snapshot_t *snap, int rows)
{
    int first = list_first(s_focus);
    int shown = rows - first;
    if (shown > 4) {
        shown = 4;
    }
    if (shown < 0) {
        shown = 0;
    }
    for (int slot = 0; slot < shown; slot++) {
        paint_list_index(snap, first + slot, rows, first);
    }
    for (int slot = 0; slot + 1 < shown; slot++) {
        portula_panel_fill(0, 48 + slot * 36 + 32, SCREEN_W, 4, COL_BG);
    }
    int bottom = shown == 0 ? 48 : 48 + (shown - 1) * 36 + 32;
    if (shown > 0) {
        portula_panel_fill(0, 48, 4, bottom - 48, COL_BG);
        portula_panel_fill(316, 48, 4, bottom - 48, COL_BG);
    }
    if (bottom < SOFT_Y) {
        portula_panel_fill(0, bottom, SCREEN_W, SOFT_Y - bottom, COL_BG);
    }
}

static void paint_list(const char *title, int rows, const portula_snapshot_t *snap)
{
    portula_panel_fill(0, STATUS_H, SCREEN_W, 48 - STATUS_H, COL_BG);
    text_at(8, 32, 200, title, COL_SECOND, COL_BG);
    paint_list_slots(snap, rows);
}

static void paint_pair(const portula_snapshot_t *snap)
{
    char line[PORTULA_LABEL_LEN];
    portula_panel_fill(0, STATUS_H, SCREEN_W, SOFT_Y - STATUS_H, COL_BG);
    text_at(8, 48, 280, "Compare", COL_SECOND, COL_BG);
    portula_format_pairing_code(line, sizeof(line), snap->pairing_code);
    text_at(8, 80, 280, line, COL_TEXT, COL_BG);
    text_at(8, 112, 280, "Circle accepts. Left mark rejects.", COL_SECOND, COL_BG);
}

static uint32_t s_diag_free;
static uint32_t s_diag_min;
static uint32_t s_diag_big;
static bool s_diag_seen;

static void diag_line(int y, const char *line)
{
    portula_panel_fill(8, y, 280, 8, COL_BG);
    text_at(8, y, 280, line, COL_TEXT, COL_BG);
}

static void paint_diag_lines(void)
{
    char line[PORTULA_LABEL_LEN];
    uint32_t free_b = (uint32_t)esp_get_free_heap_size();
    uint32_t min_b = (uint32_t)esp_get_minimum_free_heap_size();
    uint32_t big_b = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    if (s_diag_seen && free_b == s_diag_free && min_b == s_diag_min && big_b == s_diag_big) {
        return;
    }
    s_diag_free = free_b;
    s_diag_min = min_b;
    s_diag_big = big_b;
    s_diag_seen = true;
    snprintf(line, sizeof(line), "free %lu", (unsigned long)free_b);
    diag_line(64, line);
    snprintf(line, sizeof(line), "min %lu", (unsigned long)min_b);
    diag_line(80, line);
    snprintf(line, sizeof(line), "big %lu", (unsigned long)big_b);
    diag_line(96, line);
}

static void paint_diag(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    char line[PORTULA_LABEL_LEN];
    s_diag_seen = false;
    portula_panel_fill(0, STATUS_H, SCREEN_W, 120 - STATUS_H, COL_BG);
    text_at(8, 40, 280, "Diagnostics", COL_SECOND, COL_BG);
    paint_diag_lines();
    snprintf(line, sizeof(line), "ver %s", app != NULL ? app->version : "?");
    diag_line(112, line);
    portula_panel_fill(0, 120, SCREEN_W, SOFT_Y - 120, COL_BG);
}

static void paint_all(const portula_snapshot_t *snap)
{
    paint_status(snap);
    if (snap->pairing) {
        paint_pair(snap);
    } else if (s_screen == PORTULA_SCREEN_HOME) {
        paint_home(snap);
        portula_panel_fill(0, STATUS_H, SCREEN_W, 4, COL_BG);
        portula_panel_fill(0, 72, SCREEN_W, 4, COL_BG);
        portula_panel_fill(0, 120, SCREEN_W, 4, COL_BG);
        portula_panel_fill(0, 156, SCREEN_W, 4, COL_BG);
        portula_panel_fill(0, 196, SCREEN_W, SOFT_Y - 196, COL_BG);
        portula_panel_fill(0, 32, 4, 164, COL_BG);
        portula_panel_fill(316, 32, 4, 164, COL_BG);
    } else if (s_screen == PORTULA_SCREEN_DIAG) {
        paint_diag();
    } else if (s_screen == PORTULA_SCREEN_MENU) {
        paint_list("Menu", portula_nav_rows(PORTULA_SCREEN_MENU, 0), snap);
    } else if (s_screen == PORTULA_SCREEN_SETTINGS) {
        paint_list("Settings", portula_nav_rows(PORTULA_SCREEN_SETTINGS, 0), snap);
    } else {
        paint_list("Devices", list_rows_now(), snap);
    }
    paint_soft_keys();
    s_shown = *snap;
    s_painted = true;
}

static void paint_focus_move(const portula_snapshot_t *snap, int old_focus)
{
    use_accent(snap);
    if (s_screen == PORTULA_SCREEN_HOME) {
        if (old_focus >= 0 && old_focus < 3 && old_focus != s_focus) {
            paint_home_edge(old_focus, false);
        }
        if (s_focus >= 0 && s_focus < 3) {
            paint_home_edge(s_focus, true);
        }
        return;
    }
    if (s_screen == PORTULA_SCREEN_DIAG) {
        return;
    }
    int rows = list_rows_now();
    int old_first = list_first(old_focus);
    int now_first = list_first(s_focus);
    if (old_first != now_first) {
        for (int slot = 0; slot < 4; slot++) {
            paint_list_index(snap, now_first + slot, rows, now_first);
        }
        return;
    }
    paint_list_index(snap, old_focus, rows, now_first);
    paint_list_index(snap, s_focus, rows, now_first);
}

static bool needs_full(const portula_snapshot_t *snap, portula_screen_t was, int focus, bool captured)
{
    if (!s_painted || was != s_screen || focus != s_focus || captured != s_captured) {
        return true;
    }
    if (snap->pairing != s_shown.pairing || snap->pairing_code != s_shown.pairing_code) {
        return true;
    }
    if (snap->mode != s_shown.mode) {
        return true;
    }
    return false;
}

static void paint_changes(const portula_snapshot_t *snap)
{
    portula_screen_t was = s_screen;
    int focus = s_focus;
    bool captured = s_captured;
    if (snap->pairing && s_shown.pairing && s_painted && snap->pairing_code == s_shown.pairing_code &&
        was == s_screen && focus == s_focus && captured == s_captured) {
        return;
    }
    if (needs_full(snap, was, focus, captured)) {
        paint_all(snap);
        return;
    }
    if (s_screen == PORTULA_SCREEN_DIAG) {
        paint_diag_lines();
        s_shown = *snap;
        return;
    }
    if (s_screen != PORTULA_SCREEN_HOME) {
        if (snap->link != s_shown.link || snap->battery_known != s_shown.battery_known ||
            snap->battery_step != s_shown.battery_step || snap->jack != s_shown.jack) {
            paint_status(snap);
        }
        if (s_screen == PORTULA_SCREEN_SETTINGS && snap->backlight != s_shown.backlight) {
            paint_list_index(snap, 0, list_rows_now(), list_first(s_focus));
        }
        if (s_screen == PORTULA_SCREEN_DEVICES &&
            (snap->discovering != s_shown.discovering || snap->peer_gen != s_shown.peer_gen)) {
            paint_list_slots(snap, list_rows_now());
        }
        s_shown = *snap;
        return;
    }
    if (snap->link != s_shown.link || snap->battery_known != s_shown.battery_known ||
        snap->battery_step != s_shown.battery_step || snap->jack != s_shown.jack) {
        paint_status(snap);
    }
    if (snap->link != s_shown.link || snap->sample_hz != s_shown.sample_hz || snap->codec != s_shown.codec ||
        strcmp(snap->label, s_shown.label) != 0 ||
        snap->level_step != s_shown.level_step || snap->muted != s_shown.muted ||
        snap->level_known != s_shown.level_known) {
        paint_home(snap);
    }
    s_shown = *snap;
}

static int64_t dim_after_us(void)
{
    return portula_dim_after_us(portula_bridge_backlight());
}

static void ui_task(void *arg)
{
    (void)arg;
    s_active_us = esp_timer_get_time();
    if (!portula_panel_open()) {
        ESP_LOGW(TAG, "panel closed");
    } else {
        portula_panel_backlight(true);
    }

    portula_snapshot_t snap;
    memset(&snap, 0, sizeof(snap));
    while (true) {
        if (s_wake) {
            s_wake = false;
            s_dim = false;
            s_active_us = esp_timer_get_time();
            portula_input_set_dimmed(false);
            portula_panel_backlight(true);
        }
        portula_action_t action;
        while (xQueueReceive(s_actions, &action, 0) == pdTRUE) {
            portula_screen_t before = s_screen;
            int focus = s_focus;
            bool captured = s_captured;
            apply_action(action);
            if (before != s_screen) {
                s_painted = false;
            } else if (s_painted && focus != s_focus) {
                /* A key moves the focus. Repaint that edge, not the whole body (P-0061). */
                portula_snapshot_t live;
                portula_bridge_copy_snapshot(&live);
                paint_focus_move(&live, focus);
            } else if (s_painted && captured != s_captured && s_screen == PORTULA_SCREEN_HOME) {
                paint_home_edge(2, s_focus == 2);
            }
        }

        int64_t limit = dim_after_us();
        if (!s_dim && limit > 0 && esp_timer_get_time() - s_active_us >= limit) {
            s_dim = true;
            portula_input_set_dimmed(true);
            portula_panel_backlight(false);
        }

        portula_bridge_copy_snapshot(&snap);
        if (s_screen == PORTULA_SCREEN_DEVICES) {
            int rows = list_rows_now();
            if (rows > 0 && s_focus >= rows) {
                s_focus = rows - 1;
                s_painted = false;
            }
            if (s_forget_peer >= portula_bridge_copy_peers(NULL, 0)) {
                s_forget_peer = -1;
            }
        }
        paint_changes(&snap);
        vTaskDelay(pdMS_TO_TICKS(80));
    }
}

void portula_ui_start(void)
{
    s_actions = xQueueCreate(8, sizeof(portula_action_t));
    if (s_actions == NULL) {
        ESP_LOGE(TAG, "action queue failed");
        return;
    }
    portula_input_start(on_action, on_wake, NULL);
    if (xTaskCreatePinnedToCore(ui_task, "panel", 6144, NULL, 3, NULL, 1) != pdPASS) {
        ESP_LOGE(TAG, "panel task failed");
    }
}
