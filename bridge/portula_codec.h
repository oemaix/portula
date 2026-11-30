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

#include "esp_err.h"

/* Scan, then the ES8388 ADC as I2S slave. False leaves the buses closed. */
bool portula_codec_open(uint8_t gain_step, bool muted);
/* Headphone DAC. The source sequence is left unchanged. */
bool portula_codec_play(uint8_t level_step, bool muted);
void portula_codec_close(void);
bool portula_codec_ready(void);

uint8_t portula_codec_gain_max(void);
void portula_codec_set_gain(uint8_t step);
void portula_codec_set_mute(bool muted);
bool portula_codec_muted(void);

/* 44100 or 48000. The caller stops the encoder task first (P-0005). */
void portula_codec_set_rate(uint32_t sample_hz);

/* One I2S read. Times out so the encoder task can see its stop flag. */
esp_err_t portula_codec_read(void *pcm, size_t bytes, size_t *got);

/* One I2S write. Times out so the decoder task can see its stop flag. */
esp_err_t portula_codec_write(const void *pcm, size_t bytes);

/* Drop samples already sitting in the DMA. The next read then blocks on the codec clock. */
void portula_codec_drain(void);
