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
#include <stddef.h>
#include <stdint.h>

/* Pure decisions shared by the image and the host suite.
 * No ESP-IDF type lives here. SBC masks match ESP-IDF v6.1. */

#define PORTULA_LABEL_LEN 48
#define PORTULA_METER_BINS 8
#define PORTULA_PEER_MAX 8

#define PORTULA_BACKLIGHT_30S 0
#define PORTULA_BACKLIGHT_60S 1
#define PORTULA_BACKLIGHT_ALWAYS 2

#define PORTULA_GAIN_MAX 8
#define PORTULA_GAIN_DEFAULT 4

#define PORTULA_PANEL_W 320
#define PORTULA_PANEL_H 240
#define PORTULA_SCRATCH_BYTES 8192
#define PORTULA_BACKLIGHT_DUTY_FULL 255
#define PORTULA_BACKLIGHT_DUTY_DIM 16

#define PORTULA_COL_BG 0x10A2
#define PORTULA_COL_SURFACE 0x1905
#define PORTULA_COL_DIVIDER 0x29A8
#define PORTULA_COL_TEXT 0xF7BF
#define PORTULA_COL_SECOND 0x8CB4
#define PORTULA_COL_ACCENT 0x0619
#define PORTULA_COL_JACK 0x2C1D
#define PORTULA_COL_WARN 0xEAAA

#define PORTULA_LONG_US 750000
#define PORTULA_REPEAT_FIRST_US 200000
#define PORTULA_REPEAT_NEXT_US 150000

#define PORTULA_MEDIA_RETRY_MAX 40
#define PORTULA_MEDIA_RETRY_US 200000

#define PORTULA_BT_CONN 1
#define PORTULA_BT_AUDIO 2
#define PORTULA_BT_CFG 3
#define PORTULA_BT_FOUND 4
#define PORTULA_BT_NAME 5
#define PORTULA_BT_DISC_DONE 6
#define PORTULA_BT_MEDIA_ACK 7
#define PORTULA_BT_CFM 8

#define PORTULA_CTRL_QUEUE_LEN 24
#define PORTULA_FOUND_QUEUE_LEN 8

/* ESP-IDF v6.1 esp_a2d_init_state_t and esp_a2d_sep_reg_state_t. */
#define PORTULA_A2D_DEINIT_SUCCESS 0
#define PORTULA_A2D_INIT_SUCCESS 1
#define PORTULA_SEP_REG_SUCCESS 0
#define PORTULA_SEP_REG_FAIL 1

/* ESP-IDF v6.1 A2DP SBC CIE masks. */
#define PORTULA_SBC_SF_44 0x2
#define PORTULA_SBC_SF_48 0x1
#define PORTULA_SBC_CH_MONO 0x8
#define PORTULA_SBC_CH_DUAL 0x4
#define PORTULA_SBC_CH_STEREO 0x2
#define PORTULA_SBC_CH_JOINT 0x1
#define PORTULA_SBC_BLK_4 0x8
#define PORTULA_SBC_BLK_8 0x4
#define PORTULA_SBC_BLK_12 0x2
#define PORTULA_SBC_BLK_16 0x1
#define PORTULA_SBC_SUB_4 0x2
#define PORTULA_SBC_SUB_8 0x1
#define PORTULA_SBC_ALLOC_SNR 0x2
#define PORTULA_SBC_ALLOC_LOUD 0x1

#define PORTULA_MEDIA_CMD_CHECK 1
#define PORTULA_MEDIA_CMD_START 2
#define PORTULA_MEDIA_ACK_SUCCESS 0

#define PORTULA_NVS_NO_FREE_PAGES 0x110d
#define PORTULA_NVS_NEW_VERSION 0x1110

typedef enum {
    /* Not a face button. The list wraps forward. */
    PORTULA_ACTION_PREVIOUS = 1,
    PORTULA_ACTION_NEXT,
    PORTULA_ACTION_ACTIVATE,
    PORTULA_ACTION_BACK,
} portula_action_t;

typedef enum {
    PORTULA_SCREEN_HOME = 0,
    PORTULA_SCREEN_MENU,
    PORTULA_SCREEN_DEVICES,
    PORTULA_SCREEN_SETTINGS,
    PORTULA_SCREEN_DIAG,
} portula_screen_t;

typedef enum {
    PORTULA_NAV_NONE = 0,
    PORTULA_NAV_PAIR_YES,
    PORTULA_NAV_PAIR_NO,
    PORTULA_NAV_LEVEL,
    PORTULA_NAV_MUTE,
    PORTULA_NAV_PLAY,
    PORTULA_NAV_LINE_BT,
    PORTULA_NAV_BT_JACK,
    PORTULA_NAV_BACKLIGHT,
    PORTULA_NAV_INQUIRY,
    PORTULA_NAV_CONNECT,
    PORTULA_NAV_DISCONNECT,
    PORTULA_NAV_FORGET,
    PORTULA_NAV_CLEAR,
} portula_nav_cmd_t;

typedef enum {
    PORTULA_DEV_NONE = 0,
    PORTULA_DEV_SEARCH,
    PORTULA_DEV_PEER,
    PORTULA_DEV_FORGET,
    PORTULA_DEV_CLEAR,
} portula_dev_row_t;

typedef struct {
    portula_screen_t screen;
    int focus;
    bool captured;
    portula_nav_cmd_t cmd;
    int level_delta;
    int peer_index;
    /* Captured Activate is play/pause while Bluetooth-to-the-jack is the mode. */
    bool playback;
} portula_nav_t;

typedef struct {
    portula_action_t action;
    bool down;
    int64_t down_at;
    bool long_sent;
    bool repeated;
    int64_t next_repeat;
    bool swallow;
} portula_key_state_t;

typedef enum {
    PORTULA_KEY_NONE = 0,
    PORTULA_KEY_EMIT,
    PORTULA_KEY_WAKE,
} portula_key_out_t;

typedef struct {
    uint8_t addr[6];
    char name[PORTULA_LABEL_LEN];
    int8_t rssi;
    bool rssi_known;
} portula_peer_slot_t;

typedef struct {
    uint8_t count;
    portula_peer_slot_t item[PORTULA_PEER_MAX];
} portula_peer_store_t;

typedef struct {
    bool pending;
    uint8_t addr[6];
    uint32_t code;
} portula_cfm_t;

typedef struct {
    int64_t due;
    uint8_t tries;
    bool busy;
} portula_media_t;

typedef enum {
    PORTULA_MEDIA_IDLE = 0,
    PORTULA_MEDIA_CHECK,
    PORTULA_MEDIA_START,
    PORTULA_MEDIA_EXHAUSTED,
} portula_media_step_t;

typedef struct {
    uint8_t seid;
    uint8_t samp_freq;
    uint8_t ch_mode;
    uint8_t block_len;
    uint8_t num_subbands;
    uint8_t alloc_mthd;
    uint8_t min_bitpool;
    uint8_t max_bitpool;
} portula_sbc_caps_t;

typedef enum {
    PORTULA_SBC_MODE_JOINT = 0,
    PORTULA_SBC_MODE_STEREO,
    PORTULA_SBC_MODE_DUAL,
    PORTULA_SBC_MODE_MONO,
} portula_sbc_mode_t;

typedef enum {
    PORTULA_SBC_LOUDNESS = 0,
    PORTULA_SBC_SNR,
} portula_sbc_alloc_t;

typedef struct {
    int blocks;
    int subbands;
    int frames;
    int bitpool;
    portula_sbc_mode_t channel;
    bool mono;
    portula_sbc_alloc_t alloc;
    uint32_t sample_hz;
} portula_sbc_choice_t;

typedef struct {
    uint8_t reg;
    uint8_t val;
    uint8_t delay_ms;
} portula_codec_write_t;

bool portula_addr_eq(const uint8_t *a, const uint8_t *b);
bool portula_addr_zero(const uint8_t *a);
void portula_copy_label(char *dst, size_t dst_len, const char *src);
void portula_format_addr(char *dst, size_t dst_len, const uint8_t addr[6]);
void portula_copy_bt_name(char *dst, size_t dst_len, const uint8_t *src, size_t len);
void portula_format_pairing_code(char *dst, size_t dst_len, uint32_t code);

bool portula_cod_is_audio(uint32_t cod);
bool portula_cod_is_phone(uint32_t cod);
bool portula_inquiry_keep(bool has_cod, uint32_t cod, bool known);
/* phone keeps a handset as well as an audio device. The source list does not. */
bool portula_inquiry_keep_role(bool has_cod, uint32_t cod, bool known, bool phone);
bool portula_cfm_for_selected(const uint8_t addr[6], const uint8_t expect[6]);
bool portula_accept_legacy_pin(void);
bool portula_accept_passkey(void);
bool portula_cfm_replace(portula_cfm_t *cfm, const uint8_t addr[6], uint32_t code, uint8_t reject_addr[6]);
void portula_cfm_clear(portula_cfm_t *cfm);
bool portula_bt_uses_discovery_queue(uint8_t kind);
bool portula_bt_drop_is_reported(uint8_t kind);
bool portula_accept_wanted(const uint8_t *addr, const uint8_t *wanted);
bool portula_a2d_init_ok(int state);
bool portula_sep_reg_ok(int state);
bool portula_encoder_stop_result(bool task_alive, bool *stop_flag);

int portula_peer_remember(portula_peer_store_t *store, const uint8_t addr[6], const char *name, int8_t rssi, bool rssi_known);
bool portula_peer_known(const portula_peer_store_t *store, const uint8_t addr[6]);
const char *portula_peer_name(const portula_peer_store_t *store, const uint8_t addr[6]);
bool portula_peer_forget(portula_peer_store_t *store, const uint8_t addr[6]);
void portula_peer_clear(portula_peer_store_t *store);

int portula_device_row(int index, int peer_count);

void portula_meter_from_pcm(const int16_t *stereo, int frames, uint8_t bins[PORTULA_METER_BINS], bool *clip);
void portula_downmix(const int16_t *stereo, int16_t *mono, int frames);
void portula_zero_pcm(int16_t *stereo, int frames);

int portula_clamp_level(int step, int max_step);
int portula_step_level(int step, int delta, int max_step);
portula_action_t portula_face_action(int index);
uint8_t portula_cycle_backlight(uint8_t value);
int64_t portula_dim_after_us(uint8_t backlight);
const char *portula_backlight_name(uint8_t value);
const char *portula_link_name(int link);
const char *portula_rate_name(uint32_t hz);
int portula_signal_bars(int8_t rssi);

int portula_nav_rows(portula_screen_t screen, int peer_count);
void portula_nav_apply(portula_nav_t *nav, portula_action_t action, bool pairing, int peer_count, bool focused_connected);

portula_key_out_t portula_key_poll(portula_key_state_t *key, bool pressed, int64_t now, bool dimmed, bool captured, portula_action_t *emitted);

void portula_media_cancel(portula_media_t *media);
portula_media_step_t portula_media_kick(portula_media_t *media, bool have_link, bool audio);
portula_media_step_t portula_media_fail_later(portula_media_t *media, bool have_link, bool audio, int64_t now);
portula_media_step_t portula_media_poll(portula_media_t *media, bool have_link, bool audio, int64_t now);
portula_media_step_t portula_media_on_ack(portula_media_t *media, bool have_link, bool audio, uint8_t cmd, uint8_t status, int64_t now);

#define PORTULA_SBC_AIR_BITPOOL 35

/* ESP-IDF v6.1 A2DP MPEG-4 AAC CIE, as the public bitfields store them. */
#define PORTULA_AAC_OBJ_2_LC 0x40
#define PORTULA_AAC_OBJ_4_LC 0x20
#define PORTULA_AAC_SF1_44 0x01
#define PORTULA_AAC_SF2_48 0x08
#define PORTULA_AAC_CH_1 0x08
#define PORTULA_AAC_CH_2 0x04
#define PORTULA_AAC_VBR 0x01
#define PORTULA_AAC_AIR_BITRATE 128000
#define PORTULA_AAC_FRAME 1024
/* LATM header the stack writes in front of one raw AAC frame. */
#define PORTULA_AAC_LATM_OVERHEAD 20
/* 16 × 128 stereo frames. At 44.1 kHz that is about 46 ms, one AAC frame plus the encode. */
#define PORTULA_I2S_DMA_DESC 16
#define PORTULA_I2S_DMA_FRAMES 128
#define PORTULA_CODEC_SBC 0
#define PORTULA_CODEC_AAC 1

typedef struct {
    uint8_t seid;
    uint8_t drc;
    uint8_t obj_type;
    uint8_t samp_freq1;
    uint8_t ch;
    uint8_t samp_freq2;
    uint8_t br1;
    uint8_t vbr;
    uint8_t br2;
    uint8_t br3;
} portula_aac_caps_t;

typedef struct {
    bool ok;
    bool mono;
    uint32_t sample_hz;
    int bitrate;
    int frames;
} portula_aac_choice_t;

void portula_sbc_local_caps(portula_sbc_caps_t *caps);
uint8_t portula_sbc_seid(int aac_up);
void portula_sbc_choose(portula_sbc_choice_t *out, bool is_sbc, uint8_t samp_freq, uint8_t ch_mode, uint8_t block_len, uint8_t num_subbands, uint8_t alloc_mthd, uint8_t max_bitpool);
uint8_t portula_sbc_air_bitpool(uint8_t min_pool, uint8_t max_pool);
uint32_t portula_rate_from_sbc(bool is_sbc, uint8_t samp_freq);
int portula_sbc_blocks(uint8_t mask);
void portula_aac_local_caps(portula_aac_caps_t *caps, uint8_t seid, bool rate_48);
int portula_aac_bitrate_of(uint8_t br1, uint8_t br2, uint8_t br3);
int portula_aac_air_bitrate(int negotiated, uint32_t sample_hz, bool stereo);
uint16_t portula_aac_tx_limit(uint16_t mtu);
void portula_aac_choose(portula_aac_choice_t *out, bool is_aac, uint8_t obj_type, uint8_t samp_freq1, uint8_t samp_freq2, uint8_t ch, uint8_t br1, uint8_t br2, uint8_t br3);
const char *portula_codec_name(uint8_t codec);

uint8_t portula_gain_max(void);
uint8_t portula_gain_clamp(uint8_t step);
uint8_t portula_pga_reg(uint8_t step);
uint8_t portula_adc_ctrl(bool muted);
uint8_t portula_es8388_adc_power(void);
uint8_t portula_es8388_dig_hold(void);
uint8_t portula_es8388_dig_run(void);
/* Playback release. Bit 7 stays clear. The ADC release leaves the DAC down. */
uint8_t portula_es8388_dac_run(void);
uint8_t portula_es8388_same_lrck(void);
bool portula_es8388_levels_ready(uint8_t reg3, uint8_t reg14);
bool portula_rate_ok(uint32_t hz);
int portula_es8388_writes(uint8_t gain, bool muted, portula_codec_write_t *out, int cap);
/* Digital volume for registers 26 and 27. Step 8 is 0 dB. Silence is −96 dB. */
uint8_t portula_dac_vol(uint8_t step);
uint8_t portula_dac_silence(void);
/* Register 4 with both DACs up. lout1 is LOUT1/ROUT1. The other pair stays off. */
uint8_t portula_es8388_hp_power(bool lout1);
int portula_es8388_play_writes(bool lout1, uint8_t step, portula_codec_write_t *out, int cap);

/* Audio Kit master listen and sample trials. The probe logs these results. */
#define PORTULA_A1S_EDGE_MIN 32
#define PORTULA_A1S_CHANGE_MIN 32
#define PORTULA_A1S_SPAN_MIN 16

typedef enum {
    PORTULA_A1S_MASTER_GPIO27 = 0,
    PORTULA_A1S_MASTER_GPIO5,
    PORTULA_A1S_MASTER_STILL,
    PORTULA_A1S_MASTER_UNSPLIT,
} portula_a1s_master_t;

portula_a1s_master_t portula_a1s_master_result(int edges27, int edges5, int edges25);
bool portula_a1s_clock_running(int edges);

typedef enum {
    PORTULA_A1S_ASDOUT_TOGGLE = 0,
    PORTULA_A1S_ASDOUT_STILL,
    PORTULA_A1S_ASDOUT_NO_CLOCK,
} portula_a1s_asdout_t;

portula_a1s_asdout_t portula_a1s_asdout_result(int edges35, int edges27, int edges25);
bool portula_a1s_capture_moving(bool opened, int timeouts, int samples, int changed, int lo, int hi);
bool portula_a1s_capture_exact_zero(int samples, int changed, int lo, int hi);

bool portula_nvs_erase_before_retry(int32_t err);
bool portula_gpio_ok(int pin);

uint16_t portula_swap16(uint16_t color);
uint32_t portula_backlight_duty(bool full);
bool portula_clip_rect(int *x, int *y, int *w, int *h);
int portula_scratch_rows(int width);
