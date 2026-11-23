# Software

Status: baseline · 2026-11-23

The repository root is the image ([D-0004](decisions.md#d-0004-one-image)). `main/app_main.c` logs the Kconfig board profile and returns. There is no second `main/`, no `firmware/` tree, and no vendored copy of Porta or Postern.

## Planned seams

These directories are not created yet. Phase 1 adds them inside this same image.

| Piece | Owns | Does not own |
| --- | --- | --- |
| `main` | Profile, NVS init, start and stop of one mode | Pins, pixels, PCM |
| `input` | Buttons to the four actions | I2C device addresses, the codec |
| `ui` | The screen stack and the snapshot | I2S, Bluetooth, Wi-Fi |
| `bridge` | Codec, I2S, A2DP source, and in phase 2 the A2DP sink | Widgets |
| `net` | Phase 3 renderer and phase 4 sender | Bluetooth |

`ui` sends a command when the focused block is a bridge control. `bridge` answers with one snapshot: mode, link, and a short label. The snapshot has no PCM ([D-0008](decisions.md#d-0008-seam), [P-0017](pitfalls.md#p-0017-ui-seam)).

Pins and the codec address are Kconfig symbols of the board profile. GPIO `-1` and address `0x00` mean unset. A profile that is unset does not open a bus.

## NVS

When a later change calls `nvs_flash_init`, it does not erase on success. On `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND` it erases once and calls init again ([P-0049](pitfalls.md#p-0049-nvs)).

## Bluetooth, when phase 1 starts

The image then enables Classic Bluetooth and A2DP, sets `BT_A2DP_USE_EXTERNAL_CODEC`, and keeps an SBC endpoint ([P-0006](pitfalls.md#p-0006-external-codec)). `CONFIG_I2C_ISR_IRAM_SAFE` stays unset unless every callback that runs from that interrupt is in IRAM ([P-0014](pitfalls.md#p-0014-i2c-iram)). The 1 MB factory partition is too small for that Bluetooth image. The large single-app table is the one to set in the same change, not before it.

Encoding runs on its own task. The A2DP data callback does not block ([P-0007](pitfalls.md#p-0007-a2dp-callback)). The encoder task frees its own encoder ([P-0008](pitfalls.md#p-0008-encoder-task)).

## Panel, when it starts

Blocks are filled as areas. A full-frame walk and a 320×240 buffer on the main task are both rejected ([P-0018](pitfalls.md#p-0018-panel-paint)). `sdkconfig.defaults` already raises the main task stack to 16384. A generated `sdkconfig` left behind after that file changes wins over the defaults ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)).
