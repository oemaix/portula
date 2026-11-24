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

typedef enum {
    PORTULA_ACTION_PREVIOUS = 1,
    PORTULA_ACTION_NEXT,
    PORTULA_ACTION_ACTIVATE,
    PORTULA_ACTION_BACK,
} portula_action_t;

typedef void (*portula_input_cb_t)(portula_action_t action, void *ctx);
typedef void (*portula_wake_cb_t)(void *ctx);

/* Starts the button task. Pins of -1 leave the task idle. */
void portula_input_start(portula_input_cb_t on_action, portula_wake_cb_t on_wake, void *ctx);

/* While dimmed, the next press only wakes the backlight. */
void portula_input_set_dimmed(bool dimmed);

/* While captured, holding Previous or Next repeats the step. */
void portula_input_set_level_captured(bool captured);
