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

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PORTULA_LABEL_LEN 48
#define PORTULA_METER_BINS 8
#define PORTULA_PEER_MAX 8

typedef enum {
    PORTULA_MODE_IDLE = 0,
    PORTULA_MODE_LINE_BT,
} portula_mode_t;

typedef enum {
    PORTULA_LINK_DOWN = 0,
    PORTULA_LINK_WAIT,
    PORTULA_LINK_UP,
} portula_link_t;

typedef enum {
    PORTULA_JACK_UNKNOWN = 0,
    PORTULA_JACK_PRESENT,
    PORTULA_JACK_ABSENT,
} portula_jack_t;

/* Home-screen status. No PCM (D-0008). */
typedef struct {
    portula_mode_t mode;
    portula_link_t link;
    char label[PORTULA_LABEL_LEN];
    uint8_t level_step;
    uint8_t level_max;
    bool level_known;
    bool muted;
    uint8_t meter[PORTULA_METER_BINS];
    bool clip;
    portula_jack_t jack;
    bool battery_known;
    uint8_t battery_step;
    uint32_t sample_hz;
    bool discovering;
    uint8_t backlight;
    uint8_t peer_gen;
    bool pairing;
    uint32_t pairing_code;
} portula_snapshot_t;

typedef struct {
    uint8_t addr[6];
    char name[PORTULA_LABEL_LEN];
    int8_t rssi;
    bool rssi_known;
    bool connected;
} portula_peer_view_t;

/* 0 = 30 s, 1 = 60 s, 2 = always on. An unset store is 60 s. */
#define PORTULA_BACKLIGHT_30S 0
#define PORTULA_BACKLIGHT_60S 1
#define PORTULA_BACKLIGHT_ALWAYS 2

void portula_bridge_init(void);
void portula_bridge_copy_snapshot(portula_snapshot_t *out);
int portula_bridge_copy_peers(portula_peer_view_t *out, int max);
uint8_t portula_bridge_backlight(void);

void portula_bridge_select_mode(portula_mode_t mode);
void portula_bridge_connect(const uint8_t addr[6]);
void portula_bridge_disconnect(void);
void portula_bridge_inquiry(void);
void portula_bridge_level_step(int delta);
void portula_bridge_mute_toggle(void);
void portula_bridge_cycle_backlight(void);
void portula_bridge_pairing_reply(bool accept);
