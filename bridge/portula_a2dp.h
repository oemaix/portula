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

#include "esp_a2dp_api.h"
#include "portula_logic.h"

/* sink is the A2DP sink role. The source and the sink are not both up. */
bool portula_a2dp_start(bool sink);
void portula_a2dp_shutdown(void);

void portula_a2dp_connect(const uint8_t addr[6]);
void portula_a2dp_disconnect(const uint8_t addr[6]);
void portula_a2dp_unbond(const uint8_t addr[6]);
void portula_a2dp_unbond_all(void);
void portula_a2dp_media_check(void);
void portula_a2dp_media_start(void);
void portula_a2dp_media_suspend(void);
void portula_a2dp_confirm(const uint8_t addr[6], bool accept);
void portula_a2dp_set_conn(uint16_t conn_hdl, uint16_t mtu);
void portula_a2dp_inquiry(void);
void portula_a2dp_read_name(const uint8_t addr[6]);

/* Sample rate the negotiated SBC config selected. 44100 or 48000. */
uint32_t portula_a2dp_rate_from_mcc(const esp_a2d_mcc_t *mcc);

/* The encoder task frees its own encoder (P-0008).
 * Stop leaves the flag set when the task is still inside a read. */
void portula_encoder_start(const esp_a2d_mcc_t *mcc);
bool portula_encoder_stop(void);
bool portula_encoder_running(void);
void portula_decoder_start(const esp_a2d_mcc_t *mcc);
bool portula_decoder_stop(void);
/* Queues for the sink callback. The callback copies a frame and frees the stack buffer. */
bool portula_sink_bind(void);
void portula_sink_unbind(void);
/* AVRCP play or pause press. play is the key, not the current stream state.
 * The release follows the press response. */
void portula_a2dp_toggle_play(bool play);
/* True once, after the encoder asked for a stream restart (P-0071). */
bool portula_encoder_take_restart(void);

typedef struct {
    uint8_t kind;
    uint8_t addr[6];
    uint16_t conn_hdl;
    uint16_t mtu;
    uint8_t state;
    uint8_t media_cmd;
    uint8_t media_status;
    esp_a2d_mcc_t mcc;
    int8_t rssi;
    bool rssi_known;
    bool has_cod;
    uint32_t cod;
    uint32_t num_val;
    char name[48];
} portula_bt_evt_t;

/* Posted from the Bluetooth task. False means the bridge did not take it. */
bool portula_bridge_on_bt(const portula_bt_evt_t *evt);

/* Meter bins from PCM the encoder already holds. Not a snapshot of samples. */
void portula_bridge_note_pcm(const int16_t *stereo, int frames);
