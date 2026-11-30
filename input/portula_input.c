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

typedef struct {
    int gpio;
    portula_key_state_t state;
} portula_key_t;

static portula_key_t s_keys[3];
static portula_input_cb_t s_on_action;
static portula_wake_cb_t s_on_wake;
static void *s_ctx;
static volatile bool s_dimmed;
static volatile bool s_captured;

static bool pin_ok(int pin)
{
    return portula_gpio_ok(pin);
}

static void emit(portula_action_t action)
{
    if (s_on_action != NULL) {
        s_on_action(action, s_ctx);
    }
}

static void poll_key(portula_key_t *key, int64_t now)
{
    portula_action_t emitted = 0;
    portula_key_out_t out;
    if (!pin_ok(key->gpio)) {
        return;
    }
    out = portula_key_poll(&key->state, gpio_get_level((gpio_num_t)key->gpio) == 0, now, s_dimmed, s_captured, &emitted);
    if (out == PORTULA_KEY_WAKE && s_on_wake != NULL) {
        s_on_wake(s_ctx);
    } else if (out == PORTULA_KEY_EMIT) {
        emit(emitted);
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

    /* Face A is the left key, B the middle key, C the right key. */
    s_keys[0].gpio = CONFIG_PORTULA_GPIO_BTN_PREV;
    s_keys[0].state.action = portula_face_action(0);
    s_keys[1].gpio = CONFIG_PORTULA_GPIO_BTN_ACTIVATE;
    s_keys[1].state.action = portula_face_action(1);
    s_keys[2].gpio = CONFIG_PORTULA_GPIO_BTN_NEXT;
    s_keys[2].state.action = portula_face_action(2);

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

    for (int i = 0; i < 3; i++) {
        int gpio = s_keys[i].gpio;
        /* GPIO34–39 are input-only and have no pull-up. KEY3 and KEY5 do. */
        bool pull = gpio >= 0 && gpio <= 33;
        gpio_config_t io = {
            .pin_bit_mask = 1ULL << gpio,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = pull ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&io));
    }

    if (xTaskCreatePinnedToCore(input_task, "input", 3072, NULL, 4, NULL, 1) != pdPASS) {
        ESP_LOGE(TAG, "input task failed");
    }
}
