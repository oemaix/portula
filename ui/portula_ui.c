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
#include "portula_panel.h"

static const char *TAG = "portula-ui";

#define COL_BG 0x10A2
#define COL_SURFACE 0x1905
#define COL_DIVIDER 0x29A8
#define COL_TEXT 0xF7BF
#define COL_SECOND 0x8CB4
#define COL_ACCENT 0x0619
#define COL_WARN 0xEAAA

#define SCREEN_W 320
#define STATUS_H 28
#define SOFT_Y 204

typedef enum {
    SCREEN_HOME = 0,
    SCREEN_MENU,
    SCREEN_DEVICES,
    SCREEN_SETTINGS,
    SCREEN_DIAG,
} screen_t;

static QueueHandle_t s_actions;
static volatile bool s_wake;
static screen_t s_screen;
static int s_focus;
static bool s_captured;
static bool s_dim;
static int64_t s_active_us;
static portula_snapshot_t s_shown;
static bool s_painted;
static bool s_pair_keys;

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

static int row_count(void)
{
    if (s_screen == SCREEN_MENU || s_screen == SCREEN_SETTINGS) {
        return 2;
    }
    if (s_screen == SCREEN_DEVICES) {
        return 1 + portula_bridge_copy_peers(NULL, 0);
    }
    if (s_screen == SCREEN_HOME) {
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

static void apply_action(portula_action_t action)
{
    s_active_us = esp_timer_get_time();
    portula_snapshot_t live;
    portula_bridge_copy_snapshot(&live);
    if (live.pairing) {
        if (action == PORTULA_ACTION_ACTIVATE) {
            portula_bridge_pairing_reply(true);
        } else if (action == PORTULA_ACTION_BACK) {
            portula_bridge_pairing_reply(false);
        }
        return;
    }
    if (s_screen == SCREEN_HOME && s_captured) {
        if (action == PORTULA_ACTION_PREVIOUS) {
            portula_bridge_level_step(-1);
        } else if (action == PORTULA_ACTION_NEXT) {
            portula_bridge_level_step(1);
        } else if (action == PORTULA_ACTION_ACTIVATE) {
            portula_bridge_mute_toggle();
        } else if (action == PORTULA_ACTION_BACK) {
            s_captured = false;
        }
        portula_input_set_level_captured(s_captured);
        return;
    }

    if (action == PORTULA_ACTION_BACK) {
        if (s_screen == SCREEN_DIAG) {
            s_screen = SCREEN_SETTINGS;
        } else if (s_screen != SCREEN_HOME) {
            s_screen = SCREEN_HOME;
            s_focus = 0;
        }
        s_captured = false;
        portula_input_set_level_captured(false);
        return;
    }

    int count = row_count();
    if (action == PORTULA_ACTION_PREVIOUS) {
        s_focus = wrap_index(s_focus, count, -1);
        return;
    }
    if (action == PORTULA_ACTION_NEXT) {
        s_focus = wrap_index(s_focus, count, 1);
        return;
    }
    if (action != PORTULA_ACTION_ACTIVATE) {
        return;
    }

    if (s_screen == SCREEN_HOME) {
        if (s_focus == 0) {
            s_screen = SCREEN_MENU;
            s_focus = 0;
        } else if (s_focus == 1) {
            s_screen = SCREEN_DEVICES;
            s_focus = 0;
        } else {
            s_captured = true;
            portula_input_set_level_captured(true);
        }
        return;
    }
    if (s_screen == SCREEN_MENU) {
        if (s_focus == 0) {
            portula_bridge_select_mode(PORTULA_MODE_LINE_BT);
            s_screen = SCREEN_HOME;
            s_focus = 0;
        } else {
            s_screen = SCREEN_SETTINGS;
            s_focus = 0;
        }
        return;
    }
    if (s_screen == SCREEN_SETTINGS) {
        if (s_focus == 0) {
            portula_bridge_cycle_backlight();
            s_dim = false;
            portula_input_set_dimmed(false);
            portula_panel_backlight(true);
            s_active_us = esp_timer_get_time();
        } else {
            s_screen = SCREEN_DIAG;
            s_focus = 0;
        }
        return;
    }
    if (s_screen == SCREEN_DEVICES) {
        if (s_focus == 0) {
            portula_bridge_inquiry();
            return;
        }
        portula_peer_view_t peers[PORTULA_PEER_MAX];
        int n = portula_bridge_copy_peers(peers, PORTULA_PEER_MAX);
        int index = s_focus - 1;
        if (index >= 0 && index < n) {
            if (peers[index].connected) {
                portula_bridge_disconnect();
            } else {
                portula_bridge_connect(peers[index].addr);
            }
        }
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
    switch (value) {
    case PORTULA_BACKLIGHT_30S:
        return "30 s";
    case PORTULA_BACKLIGHT_ALWAYS:
        return "On";
    default:
        return "60 s";
    }
}

static const char *link_name(portula_link_t link)
{
    if (link == PORTULA_LINK_UP) {
        return "link up";
    }
    if (link == PORTULA_LINK_WAIT) {
        return "link wait";
    }
    return "link down";
}

static const char *rate_name(uint32_t hz)
{
    if (hz == 48000) {
        return "48 kHz";
    }
    return "44.1 kHz";
}

static void paint_soft_keys(void)
{
    const char *prev = "Prev";
    const char *act = "Open";
    const char *next = "Next";
    const char *back = "Back";
    if (s_pair_keys) {
        prev = NULL;
        act = "Yes";
        next = NULL;
    } else if (s_screen == SCREEN_HOME && !s_captured) {
        back = NULL;
    } else if (s_screen == SCREEN_HOME && s_captured) {
        prev = "Down";
        act = "Mute";
        next = "Up";
    } else if (s_screen == SCREEN_DIAG) {
        prev = NULL;
        act = NULL;
        next = NULL;
    }
    portula_panel_fill(0, SOFT_Y, SCREEN_W, 36, COL_BG);
    portula_panel_fill(0, SOFT_Y, SCREEN_W, 1, COL_DIVIDER);
    portula_panel_fill(106, SOFT_Y, 1, 36, COL_DIVIDER);
    portula_panel_fill(213, SOFT_Y, 1, 36, COL_DIVIDER);
    const char *labels[3] = {prev, act, next};
    const int origin[3] = {0, 107, 214};
    for (int i = 0; i < 3; i++) {
        if (labels[i] == NULL) {
            continue;
        }
        int width = (int)strlen(labels[i]) * 8;
        int x = origin[i] + (106 - width) / 2;
        text_at(x, SOFT_Y + 6, 100, labels[i], COL_TEXT, COL_BG);
    }
    if (back != NULL) {
        int width = (int)strlen(back) * 8;
        text_at(107 + (106 - width) / 2, SOFT_Y + 20, 100, back, COL_SECOND, COL_BG);
    }
}

static void paint_status(const portula_snapshot_t *snap)
{
    portula_panel_fill(0, 0, SCREEN_W, STATUS_H, COL_BG);
    portula_panel_fill(4, 6, 72, 16, COL_ACCENT);
    text_at(8, 10, 64, "Line BT", COL_BG, COL_ACCENT);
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
        uint16_t color = snap->link == PORTULA_LINK_UP ? COL_ACCENT : COL_SECOND;
        portula_panel_fill(x + 3, 10, 6, 6, color);
    }
    portula_panel_fill(0, STATUS_H - 1, SCREEN_W, 1, COL_DIVIDER);
}

static void paint_home(const portula_snapshot_t *snap)
{
    char line[PORTULA_LABEL_LEN];
    const int xs = 4;
    const int ws = 312;
    struct {
        int y;
        int h;
    } stops[3] = {{32, 40}, {76, 44}, {160, 36}};

    portula_panel_fill(0, STATUS_H, SCREEN_W, SOFT_Y - STATUS_H, COL_BG);
    for (int i = 0; i < 3; i++) {
        uint16_t edge = (s_focus == i) ? COL_ACCENT : COL_DIVIDER;
        portula_panel_fill(xs, stops[i].y, ws, stops[i].h, COL_SURFACE);
        outline(xs, stops[i].y, ws, stops[i].h, edge);
    }
    text_at(12, 40, 280, "Jack > Bluetooth", COL_ACCENT, COL_SURFACE);
    snprintf(line, sizeof(line), "SBC  %s  %s", rate_name(snap->sample_hz), link_name(snap->link));
    text_at(12, 54, 280, line, COL_TEXT, COL_SURFACE);

    text_at(12, 90, 280, snap->label[0] != '\0' ? snap->label : "No sink", COL_TEXT, COL_SURFACE);

    portula_panel_fill(4, 124, 312, 32, COL_SURFACE);
    int meter_x = 12;
    for (int i = 0; i < PORTULA_METER_BINS; i++) {
        int h = (snap->meter[i] * 24) / 255;
        if (h < 1) {
            h = 1;
        }
        portula_panel_fill(meter_x + i * 14, 152 - h, 10, h, COL_ACCENT);
    }
    if (snap->clip) {
        text_at(220, 136, 80, "Clip", COL_WARN, COL_SURFACE);
    }

    int inner = 240;
    int fill = 0;
    if (snap->level_known && snap->level_max > 0) {
        fill = (snap->level_step * inner) / snap->level_max;
    }
    portula_panel_fill(12, 168, inner, 10, COL_DIVIDER);
    if (fill > 0) {
        portula_panel_fill(12, 168, fill, 10, snap->muted ? COL_WARN : COL_ACCENT);
    }
    if (!snap->level_known) {
        text_at(12, 182, 200, "No codec", COL_SECOND, COL_SURFACE);
    } else if (snap->muted) {
        text_at(12, 182, 80, "Mute", COL_WARN, COL_SURFACE);
    }
}

static void paint_row(int y, int h, bool focused, bool marked, const char *text, const char *extra)
{
    portula_panel_fill(4, y, 312, h, COL_SURFACE);
    outline(4, y, 312, h, focused ? COL_ACCENT : COL_DIVIDER);
    if (marked) {
        portula_panel_fill(6, y + 4, 4, h - 8, COL_ACCENT);
    }
    text_at(16, y + (h - 8) / 2, extra != NULL ? 180 : 280, text, COL_TEXT, COL_SURFACE);
    if (extra != NULL) {
        int width = (int)strlen(extra) * 8;
        text_at(300 - width, y + (h - 8) / 2, 120, extra, COL_SECOND, COL_SURFACE);
    }
}

static int signal_bars(int8_t rssi)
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

static void paint_list(const char *title, int rows, const portula_snapshot_t *snap)
{
    (void)snap;
    portula_panel_fill(0, STATUS_H, SCREEN_W, SOFT_Y - STATUS_H, COL_BG);
    text_at(8, 32, 200, title, COL_SECOND, COL_BG);
    int visible = 4;
    int first = 0;
    if (s_focus >= visible) {
        first = s_focus - visible + 1;
    }
    portula_peer_view_t peers[PORTULA_PEER_MAX];
    int peers_n = 0;
    if (s_screen == SCREEN_DEVICES) {
        peers_n = portula_bridge_copy_peers(peers, PORTULA_PEER_MAX);
    }
    for (int slot = 0; slot < visible; slot++) {
        int index = first + slot;
        if (index >= rows) {
            break;
        }
        int y = 48 + slot * 36;
        bool marked = false;
        const char *text = "";
        const char *extra = NULL;
        char name[PORTULA_LABEL_LEN];
        name[0] = '\0';
        if (s_screen == SCREEN_MENU) {
            text = index == 0 ? "Line to Bluetooth" : "Settings";
            marked = index == 0 && snap->mode == PORTULA_MODE_LINE_BT;
        } else if (s_screen == SCREEN_SETTINGS) {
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
            continue;
        }
        paint_row(y, 32, index == s_focus, marked, text, extra);
    }
}

static void paint_pair(const portula_snapshot_t *snap)
{
    char line[PORTULA_LABEL_LEN];
    portula_panel_fill(0, STATUS_H, SCREEN_W, SOFT_Y - STATUS_H, COL_BG);
    text_at(8, 48, 280, "Compare", COL_SECOND, COL_BG);
    snprintf(line, sizeof(line), "%06lu", (unsigned long)snap->pairing_code);
    text_at(8, 80, 280, line, COL_TEXT, COL_BG);
    text_at(8, 112, 280, "Yes accepts. Back rejects.", COL_SECOND, COL_BG);
}

static void paint_diag(void)
{
    char line[PORTULA_LABEL_LEN];
    const esp_app_desc_t *app = esp_app_get_description();
    portula_panel_fill(0, STATUS_H, SCREEN_W, SOFT_Y - STATUS_H, COL_BG);
    text_at(8, 40, 280, "Diagnostics", COL_SECOND, COL_BG);
    snprintf(line, sizeof(line), "free %lu", (unsigned long)esp_get_free_heap_size());
    text_at(8, 64, 280, line, COL_TEXT, COL_BG);
    snprintf(line, sizeof(line), "min %lu", (unsigned long)esp_get_minimum_free_heap_size());
    text_at(8, 80, 280, line, COL_TEXT, COL_BG);
    snprintf(line, sizeof(line), "big %lu",
             (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    text_at(8, 96, 280, line, COL_TEXT, COL_BG);
    snprintf(line, sizeof(line), "ver %s", app != NULL ? app->version : "?");
    text_at(8, 112, 280, line, COL_TEXT, COL_BG);
}

static void paint_all(const portula_snapshot_t *snap)
{
    s_pair_keys = snap->pairing;
    paint_status(snap);
    if (snap->pairing) {
        paint_pair(snap);
    } else if (s_screen == SCREEN_HOME) {
        paint_home(snap);
    } else if (s_screen == SCREEN_DIAG) {
        paint_diag();
    } else if (s_screen == SCREEN_MENU) {
        paint_list("Menu", 2, snap);
    } else if (s_screen == SCREEN_SETTINGS) {
        paint_list("Settings", 2, snap);
    } else {
        int rows = 1 + portula_bridge_copy_peers(NULL, 0);
        paint_list("Devices", rows, snap);
    }
    paint_soft_keys();
    s_shown = *snap;
    s_painted = true;
}

static bool meter_changed(const portula_snapshot_t *snap)
{
    return memcmp(s_shown.meter, snap->meter, sizeof(snap->meter)) != 0 || s_shown.clip != snap->clip;
}

static bool needs_full(const portula_snapshot_t *snap, screen_t was, int focus, bool captured)
{
    if (!s_painted || was != s_screen || focus != s_focus || captured != s_captured) {
        return true;
    }
    if (snap->pairing != s_shown.pairing || snap->pairing_code != s_shown.pairing_code) {
        return true;
    }
    if (s_screen != SCREEN_HOME) {
        return snap->discovering != s_shown.discovering || strcmp(snap->label, s_shown.label) != 0 ||
               snap->link != s_shown.link || snap->peer_gen != s_shown.peer_gen ||
               snap->backlight != s_shown.backlight;
    }
    return false;
}

static void paint_changes(const portula_snapshot_t *snap)
{
    screen_t was = s_screen;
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
    if (s_screen == SCREEN_DIAG) {
        paint_diag();
        s_shown = *snap;
        return;
    }
    if (s_screen != SCREEN_HOME) {
        return;
    }
    if (snap->link != s_shown.link || snap->battery_known != s_shown.battery_known ||
        snap->battery_step != s_shown.battery_step || snap->jack != s_shown.jack) {
        paint_status(snap);
    }
    if (snap->link != s_shown.link || snap->sample_hz != s_shown.sample_hz ||
        strcmp(snap->label, s_shown.label) != 0 || meter_changed(snap) ||
        snap->level_step != s_shown.level_step || snap->muted != s_shown.muted ||
        snap->level_known != s_shown.level_known) {
        paint_home(snap);
    }
    s_shown = *snap;
}

static int64_t dim_after_us(void)
{
    switch (portula_bridge_backlight()) {
    case PORTULA_BACKLIGHT_30S:
        return 30 * 1000000LL;
    case PORTULA_BACKLIGHT_ALWAYS:
        return 0;
    default:
        return 60 * 1000000LL;
    }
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
            screen_t before = s_screen;
            int focus = s_focus;
            bool captured = s_captured;
            apply_action(action);
            if (before != s_screen || focus != s_focus || captured != s_captured) {
                s_painted = false;
            }
        }

        int64_t limit = dim_after_us();
        if (!s_dim && limit > 0 && esp_timer_get_time() - s_active_us >= limit) {
            s_dim = true;
            portula_input_set_dimmed(true);
            portula_panel_backlight(false);
        }

        portula_bridge_copy_snapshot(&snap);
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
