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

The image enables Classic Bluetooth and A2DP, sets `BT_A2DP_USE_EXTERNAL_CODEC`, and keeps one SBC endpoint ([P-0006](pitfalls.md#p-0006-external-codec)). `BT_A2DP_SEP_NUM_MAX` is 3 so a discover response can hold the SBC sink after an AAC sink ([P-0069](pitfalls.md#p-0069-discover-window)). AAC stays unregistered. That endpoint advertises 44.1 kHz and 48 kHz, every channel mode, every block length, 4 and 8 subbands, both allocation methods, and bitpool 2–53. A narrower maximum is rejected when the headset writes its own configuration ([P-0067](pitfalls.md#p-0067-sbc-bitpool)). Phase 1 does not call `esp_wifi_init`. On IDF 6.1 `CONFIG_ESP_WIFI_ENABLED` has no prompt, so the SoC default stays. Before `esp_bt_controller_init` the image releases the BLE pool with `esp_bt_controller_mem_release(ESP_BT_MODE_BLE)`. `CONFIG_I2C_ISR_IRAM_SAFE` stays unset ([P-0014](pitfalls.md#p-0014-i2c-iram)). The large single-app partition table is set in this same change. Flash size stays at the IDF default until a profile names the part on the bench.

ESP-IDF v6.1 takes encoded frames through `esp_a2d_source_audio_data_send`. The CPU runs at 240 MHz. The tick is 1 ms. The encoder task is on CPU 1 at priority 2, below the panel, and it reads I2S, encodes, and sends. That send is not the Bluetooth callback. The frame on the air uses bitpool 35 when the peer's range includes it. The I2S read is the sample clock when the DMA still has to fill. Stale DMA samples are discarded once when the encoder starts. The task does not start the next send until one sample period has elapsed ([P-0074](pitfalls.md#p-0074-frame-period)). A rejected send does not retry on the tick. A full tx queue drops its oldest frame and still signals the stack, so the stream stays up ([P-0078](pitfalls.md#p-0078-tx-queue-drop)). Sends that keep failing for another reason suspend the stream and start it again ([P-0071](pitfalls.md#p-0071-tx-queue)). A missed read becomes silence ([P-0007](pitfalls.md#p-0007-a2dp-callback)). The encoder task frees its own encoder ([P-0008](pitfalls.md#p-0008-encoder-task)). The panel task shares CPU 1 and does not call the encoder. The Bluetooth task stays on CPU 0.

The uncongest callback is posted to the Bluetooth task and runs after `l2cu_check_channel_congestion` returns ([P-0080](pitfalls.md#p-0080-uncongest-defer)). A failed post retries on a later send and on a short alarm. The callback still runs after that call returns, including when the hold queue has not fallen yet ([P-0081](pitfalls.md#p-0081-uncongest-post)). The posted callback then serves the link queue with the flag clear. A send that still runs while the flag is set logs `l2cab is_cong_cback_context` ([P-0075](pitfalls.md#p-0075-uncongest-send)). The home screen does not compute or draw the level histogram.

The mode reconnects the stored sink address. Inquiry results are listed and are not connected until the listener activates a row ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen)). That row is the accept for SSP confirm. The image answers the confirm for that address when the stack asks, and it does not wait for a second press. A confirm for any other address is rejected. A legacy PIN request is rejected. A passkey entry request is rejected. AVRCP is initialized before A2DP so a headset can open AVCTP ([P-0066](pitfalls.md#p-0066-headset-confirm)). `portula-bt` logs the bond, authentication, encryption, the ACL reason, the A2DP state, and any sink codec caps the stack reports. Discovery results use a separate queue from connection and media events, so a search does not discard those events.

Devices can forget one remembered sink, or clear every sink. Either action drops that address from the list, from the stored last sink, and from the Bluetooth bond list when the radio is up.

The Core Basic codec is the ES8388 at the address the scan ACKs, slave, 16-bit, MCLK/LRCK 256, microphone input on LIN1/RIN1. Register 43 is set so the ADC and the DAC share the one LRCK pin while the ADC digital block is still in reset. After the word clock is running, the 0 dB volume and the high-pass writes land, and only then does register 2 start that block with its power-down bit clear. A missed level write is tried again before that release. Register 2 stays held when register 3 still reads powered down ([P-0082](pitfalls.md#p-0082-level-retry)). The clocks keep running ([P-0077](pitfalls.md#p-0077-same-lrck)). The volume write uses the soft ramp off, and both high-pass filters are off, because the default −96 dB and a constant code through the default filters hold the data pin low ([P-0065](pitfalls.md#p-0065-asdout-level)). Setting the ADC power-down bit stalls the control bus ([P-0076](pitfalls.md#p-0076-adc-digital-reset)). The module microphone switch is opened when its register reads closed. The DAC stays powered down. DOUT is held idle and is not an I2S pin, so phase 1 does not clock the bottom-board lamps. The log names the infrared load on SCLK and the MAX4466 on DIN; those loads are still there ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). The jack-insert bit is not read ([P-0053](pitfalls.md#p-0053-m144-register-sheet)). The removed Core cell is not shown as the pack, so the battery step stays unknown. The gain step is the ES8388 PGA step, 0 through 8. The screen does not turn that step into a decibel label.

A mode change stops the radio that is up, stores the new mode, and starts the other radio only after the first has stopped. A reboot is not required for that handoff ([P-0002](pitfalls.md#p-0002-one-radio)).

## Host suite

`test/run` compiles `test/portula_test.c` with `logic/` and the font, runs that program, checks the L2CAP patch script on a scratch copy, then builds this image. The working directory is the repository root. The program is not a second image ([P-0044](pitfalls.md#p-0044-one-image), [P-0059](pitfalls.md#p-0059-host-suite)). It does not open a bus, flash a board, or hear the jack ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test)).

## Panel

Blocks are filled as areas. A full-frame walk and a 320×240 buffer on the main task are both rejected ([P-0018](pitfalls.md#p-0018-panel-paint)). One scratch buffer of at most 8 KB is the animation space ([ui design](ui-design.md#painting)). `esp_lcd_panel_io_tx_color` queues that buffer, so the panel task waits until the transfer finishes before drawing into it again ([P-0060](pitfalls.md#p-0060-panel-color-buffer)). `sdkconfig.defaults` already raises the main task stack to 16384. A generated `sdkconfig` left behind after that file changes wins over the defaults ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)). Phase 1 does not mount the TF card. The panel is the SPI user. The drawing path is this image, not ESP-ADF, LVGL, or an Arduino graphics library ([P-0056](pitfalls.md#p-0056-second-framework)).
