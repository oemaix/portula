# Architecture

Status: baseline · 2026-11-23

Portula is one ESP32 and one image. A board profile is chosen when the image is built ([D-0004](decisions.md#d-0004-one-image)). The radio runs one mode:

| Mode | In | Out | Radio |
| --- | --- | --- | --- |
| Line to Bluetooth | 3.5 mm, via the codec ADC | A2DP source | Classic Bluetooth |
| Bluetooth to the jack | A2DP sink | 3.5 mm, via the codec DAC | Classic Bluetooth |
| Network to the jack | AirPlay or DLNA renderer | 3.5 mm, via the codec DAC | Wi-Fi |
| Line to the network | 3.5 mm, via the codec ADC | AirPlay or DLNA sender | Wi-Fi |

Starting one mode stops the others. A second module is not added to keep Wi-Fi and A2DP up together ([P-0002](pitfalls.md#p-0002-one-radio)).

## Boards

| Order | Target | What it must provide | When |
| --- | --- | --- | --- |
| First | Core Basic (2018.3) + M5 Audio + M5 GO Bottom | Screen, buttons, a codec with ADC and DAC, a battery base | Phase 1 |
| First | ESP32-A1S kit + a small I2C or SPI screen | The module's codec and jacks, buttons, a screen whose part is not chosen | Phase 1 |
| Later | Atom Lite + codec board + Atomic Battery Base | One button, one RGB LED, no screen. The codec board has to include a DAC before phase 2 | After that board exists |

Details and the unchecked items are [hardware](hardware.md).

## Clocks

One side drives the I2S bit clock and word clock. The codec is the master where the ESP32 cannot produce the master clock the codec requires, which is the Atom Lite candidate. The Core Basic and A1S clocks are not assigned until those pin maps exist ([P-0012](pitfalls.md#p-0012-one-clock-master)).

The sample format is 16-bit stereo at 44.1 kHz or 48 kHz. This chip does not resample ([D-0006](decisions.md#d-0006-pcm)).

## Bluetooth

The phase 1 session is an A2DP source using SBC. AAC is registered only after SBC has passed on that board and the free heap is written down ([P-0004](pitfalls.md#p-0004-sbc-first)). Phase 2 is an A2DP sink. The sink and the source are different modes, not two endpoints of one simultaneous session.

Pairing uses the screen. Inquiry is not the picker ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen)).

## Seams

The screen posts a command. The bridge publishes a snapshot: mode, link, and a short label. PCM does not cross that seam ([D-0008](decisions.md#d-0008-seam)). GPIO numbers live in the board profile's Kconfig, not in the bridge's default file ([P-0011](pitfalls.md#p-0011-foreign-pins)).

## What this skeleton runs

`app_main` logs the profile. I2S, the codec, Bluetooth, Wi-Fi, and the panel are not started.
