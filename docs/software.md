# Software

Status: phase 1 · 2026-11-25

The repository root is the image ([D-0004](decisions.md#d-0004-one-image)). `main/app_main.c` logs the Kconfig board profile. On the Core Basic profile it starts NVS, the bridge, and the panel. There is no second `main/`, no `firmware/` tree, and no vendored copy of Porta or Postern. Audio stays in this image: I2S, the codec, and A2DP. ESP-ADF is not a component ([P-0056](pitfalls.md#p-0056-second-framework)). `probe/` is linked with this image. `CONFIG_PORTULA_A1S_PIN_PROBE` calls it and returns before the product path. The switch is off unless the bench build turns it on ([D-0029](decisions.md#d-0029-a1s-pin-probe)).

## Seams

Phase 1 adds these directories beside `main/`. `net/` waits for phase 3.

| Piece | Owns | Does not own |
| --- | --- | --- |
| `logic` | Decisions the image and the host suite both call: names, peers, meter, keys, navigation, SBC, codec bytes | Tasks, buses, pixels |
| `main` | Profile, NVS init, start and stop of one mode | Pins, pixels, PCM |
| `input` | Buttons to the four actions. A wake press while the backlight is dim is not an action | I2C device addresses, the codec |
| `ui` | The screen stack and painting | I2S, Bluetooth, Wi-Fi, I2C |
| `bridge` | Codec, I2S, A2DP source, and in phase 2 the A2DP sink | Widgets |
| `probe` | The Audio Kit Figure 7 scan, the bit-clock trials, and the key levels, when the bench switch is on | The board profile, the product I2S path, the panel, Bluetooth |
| `net` | Phase 3 renderer and phase 4 sender | Bluetooth |

`ui` sends a command when the focused stop is a bridge control. `bridge` answers with one snapshot: mode, link, a short label, the level step, meter bins, a clip flag, jack presence when the board has a reading, the battery step, the backlight choice, a peer-list generation, and a pairing code while numeric comparison is open. The snapshot has no PCM ([D-0008](decisions.md#d-0008-seam), [P-0017](pitfalls.md#p-0017-ui-seam)). Names in that snapshot fit a fixed 48-byte buffer.

Pins and the codec address are Kconfig symbols of the board profile. GPIO `-1` and address `0x00` mean unset. A profile that is unset does not open a bus. Readings in [hardware](hardware.md) stay out of Kconfig until the decision for that board closes.

## NVS

`app_main` calls `nvs_flash_init` on the Core Basic profile and does not erase on success. On `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND` it erases once and calls init again ([P-0049](pitfalls.md#p-0049-nvs)).

The values restored at boot are the selected mode, the level step for that mode, the last sink address, and the backlight timeout. Wi-Fi credentials are stored when phase 3 has a network to join. Jack standard and lamp brightness are not keys.

## Bluetooth

The image enables Classic Bluetooth and A2DP, sets `BT_A2DP_USE_EXTERNAL_CODEC`, and keeps one SBC endpoint ([P-0006](pitfalls.md#p-0006-external-codec)). Phase 1 does not call `esp_wifi_init`. On IDF 6.1 `CONFIG_ESP_WIFI_ENABLED` has no prompt, so the SoC default stays. Before `esp_bt_controller_init` the image releases the BLE pool with `esp_bt_controller_mem_release(ESP_BT_MODE_BLE)`. `CONFIG_I2C_ISR_IRAM_SAFE` stays unset ([P-0014](pitfalls.md#p-0014-i2c-iram)). The large single-app partition table is set in this same change. Flash size stays at the IDF default until a profile names the part on the bench.

ESP-IDF v6.1 takes encoded frames through `esp_a2d_source_audio_data_send`. The encoder task on CPU 0 reads I2S, encodes, and sends. That send is not the Bluetooth callback. A full transmit queue drops the frame, and a missed read becomes silence ([P-0007](pitfalls.md#p-0007-a2dp-callback)). The encoder task frees its own encoder ([P-0008](pitfalls.md#p-0008-encoder-task)). The panel task is on CPU 1 and does not call the encoder.

The mode reconnects the stored sink address. Inquiry results are listed and are not connected until the listener activates a row ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen)). A legacy PIN request is rejected. A passkey entry request is rejected. Numeric comparison is shown on the screen and accepted only after Activate, and only for the address the listener selected. Back rejects it. Discovery results use a separate queue from connection and media events, so a search does not discard those events.

The Core Basic codec is the ES8388 at the address the scan ACKs, slave, 16-bit, MCLK/LRCK 256, microphone input on LIN1/RIN1. The DAC stays powered down. DOUT is held idle and is not an I2S pin, so phase 1 does not clock the bottom-board lamps. The log names the infrared load on SCLK and the MAX4466 on DIN; those loads are still there ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). The jack-insert bit is not read ([P-0053](pitfalls.md#p-0053-m144-register-sheet)). The removed Core cell is not shown as the pack, so the battery step stays unknown. The gain step is the ES8388 PGA step, 0 through 8. The screen does not turn that step into a decibel label.

A mode change stops the radio that is up, stores the new mode, and starts the other radio only after the first has stopped. A reboot is not required for that handoff ([P-0002](pitfalls.md#p-0002-one-radio)).

## Host suite

`test/run` compiles `test/portula_test.c` with `logic/` and the font, runs that program, then builds this image. The working directory is the repository root. The program is not a second image ([P-0044](pitfalls.md#p-0044-one-image), [P-0059](pitfalls.md#p-0059-host-suite)). It does not open a bus, flash a board, or hear the jack ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test)).

## Panel

Blocks are filled as areas. A full-frame walk and a 320×240 buffer on the main task are both rejected ([P-0018](pitfalls.md#p-0018-panel-paint)). One scratch buffer of at most 8 KB is the animation space ([ui design](ui-design.md#painting)). `esp_lcd_panel_io_tx_color` queues that buffer, so the panel task waits until the transfer finishes before drawing into it again ([P-0060](pitfalls.md#p-0060-panel-color-buffer)). `sdkconfig.defaults` already raises the main task stack to 16384. A generated `sdkconfig` left behind after that file changes wins over the defaults ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)). Phase 1 does not mount the TF card. The panel is the SPI user. The drawing path is this image, not ESP-ADF, LVGL, or an Arduino graphics library ([P-0056](pitfalls.md#p-0056-second-framework)).
