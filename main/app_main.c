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

#include "esp_log.h"

static const char *TAG = "portula";

void app_main(void)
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
