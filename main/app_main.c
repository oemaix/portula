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

#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "portula_bridge.h"
#include "portula_logic.h"
#include "portula_ui.h"

#if defined(CONFIG_PORTULA_A1S_PIN_PROBE)
#include "portula_a1s_pin_probe.h"
#endif

static const char *TAG = "portula";

static void log_profile(void)
{
#if defined(CONFIG_PORTULA_BOARD_CORE_BASIC)
    ESP_LOGI(TAG, "board profile: core-basic");
#elif defined(CONFIG_PORTULA_BOARD_A1S)
    ESP_LOGI(TAG, "board profile: a1s");
#elif defined(CONFIG_PORTULA_BOARD_ATOM_LITE)
    ESP_LOGI(TAG, "board profile: atom-lite");
#else
    ESP_LOGI(TAG, "board profile: unset");
#endif
}

static esp_err_t nvs_open_store(void)
{
    esp_err_t err = nvs_flash_init();
    if (portula_nvs_erase_before_retry((int32_t)err)) {
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            return err;
        }
        err = nvs_flash_init();
    }
    return err;
}

void app_main(void)
{
#if defined(CONFIG_PORTULA_A1S_PIN_PROBE)
    /* Bench pass. NVS, the bridge, and the panel stay down (D-0029). */
    portula_a1s_pin_probe();
    return;
#endif
    log_profile();

#if defined(CONFIG_PORTULA_BOARD_CORE_BASIC) || defined(CONFIG_PORTULA_BOARD_A1S)
    esp_err_t err = nvs_open_store();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs init failed: %s", esp_err_to_name(err));
        return;
    }
    portula_bridge_init();
    portula_ui_start();
#else
    /* Atom Lite stays closed until that board exists (D-0003, D-0018). */
    ESP_LOGI(TAG, "phase 1 buses stay closed for this profile");
#endif
}
