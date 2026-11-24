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

#include "portula_input.h"

#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "portula-in";

#define PORTULA_LONG_US 750000
#define PORTULA_REPEAT_FIRST_US 200000
#define PORTULA_REPEAT_NEXT_US 150000

typedef struct {
    int gpio;
    portula_action_t action;
    bool level;
    bool down;
    int64_t down_at;
    bool long_sent;
    bool repeated;
    int64_t next_repeat;
    bool swallow;
} portula_key_t;

static portula_key_t s_keys[3];
static portula_input_cb_t s_on_action;
static portula_wake_cb_t s_on_wake;
static void *s_ctx;
static volatile bool s_dimmed;
static volatile bool s_captured;

static bool pin_ok(int pin)
{
    return pin >= 0 && pin <= 39;
}

static void emit(portula_action_t action)
{
    if (s_on_action != NULL) {
        s_on_action(action, s_ctx);
    }
}

static void poll_key(portula_key_t *key, int64_t now)
{
    if (!pin_ok(key->gpio)) {
        return;
    }
    bool pressed = gpio_get_level((gpio_num_t)key->gpio) == 0;

    if (pressed && !key->down) {
        key->down = true;
        key->down_at = now;
        key->long_sent = false;
        key->repeated = false;
        key->next_repeat = now + PORTULA_REPEAT_FIRST_US;
        if (s_dimmed) {
            key->swallow = true;
            if (s_on_wake != NULL) {
                s_on_wake(s_ctx);
            }
        } else {
            key->swallow = false;
        }
        return;
    }

    if (!pressed && key->down) {
        key->down = false;
        if (key->swallow) {
            key->swallow = false;
            return;
        }
        if (!key->long_sent && !key->repeated) {
            emit(key->action);
        }
        return;
    }

    if (!pressed || key->swallow) {
        return;
    }

    if (key->action == PORTULA_ACTION_ACTIVATE && !key->long_sent &&
        now - key->down_at >= PORTULA_LONG_US) {
        key->long_sent = true;
        emit(PORTULA_ACTION_BACK);
        return;
    }

    if (s_captured && !key->long_sent &&
        (key->action == PORTULA_ACTION_PREVIOUS || key->action == PORTULA_ACTION_NEXT) &&
        now >= key->next_repeat) {
        key->repeated = true;
        key->next_repeat = now + PORTULA_REPEAT_NEXT_US;
        emit(key->action);
    }
}

static void input_task(void *arg)
{
    (void)arg;
    while (true) {
        int64_t now = esp_timer_get_time();
        for (int i = 0; i < 3; i++) {
            poll_key(&s_keys[i], now);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void portula_input_set_dimmed(bool dimmed)
{
    s_dimmed = dimmed;
}

void portula_input_set_level_captured(bool captured)
{
    s_captured = captured;
}

void portula_input_start(portula_input_cb_t on_action, portula_wake_cb_t on_wake, void *ctx)
{
    s_on_action = on_action;
    s_on_wake = on_wake;
    s_ctx = ctx;

    s_keys[0].gpio = CONFIG_PORTULA_GPIO_BTN_PREV;
    s_keys[0].action = PORTULA_ACTION_PREVIOUS;
    s_keys[1].gpio = CONFIG_PORTULA_GPIO_BTN_ACTIVATE;
    s_keys[1].action = PORTULA_ACTION_ACTIVATE;
    s_keys[2].gpio = CONFIG_PORTULA_GPIO_BTN_NEXT;
    s_keys[2].action = PORTULA_ACTION_NEXT;

    bool ready = true;
    for (int i = 0; i < 3; i++) {
        if (!pin_ok(s_keys[i].gpio)) {
            ready = false;
            break;
        }
    }
    if (!ready) {
        ESP_LOGI(TAG, "buttons unset");
        return;
    }

    uint64_t mask = 0;
    for (int i = 0; i < 3; i++) {
        mask |= 1ULL << s_keys[i].gpio;
    }
    gpio_config_t io = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));

    if (xTaskCreatePinnedToCore(input_task, "input", 3072, NULL, 4, NULL, 1) != pdPASS) {
        ESP_LOGE(TAG, "input task failed");
    }
}
