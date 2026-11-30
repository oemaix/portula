# Architecture

Status: baseline · 2026-11-25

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
| First | Core Basic PCB 2018.03 + Module Audio (M144) + M5GO Bottom (A014) | 320×240 TN panel, three buttons, an ES8388, a battery. The bottom board shares I2S pins with the module. A replacement pack is open ([D-0030](decisions.md#d-0030-core-pack)) | Phase 1 and phase 2 |
| First | ESP32-Audio-Kit V2.2 + Waveshare 2.4inch LCD Module | ESP32-A1S with an ES8388, six keys, jacks, and a 240×320 ILI9341 on 4-wire SPI. The kit PCB has no panel of its own | Phase 1 source path. Bluetooth to the jack is the end of phase 2 |
| Later | Atom Lite + codec board + Atomic Battery Base | One button, one RGB LED, no screen. The codec board has to include a DAC before phase 2 | After that board exists |

Details and the unchecked items are [hardware](hardware.md).

## Clocks

One side drives the I2S bit clock and word clock. The codec is the master where the ESP32 cannot produce the master clock the codec requires. That is the Atom Lite case: GPIO0, GPIO1, and GPIO3 are not on its header. On the 2018.03 Core, M144 side A puts MCLK on GPIO0, the bit clock on GPIO13, and the word clock on GPIO12 ([D-0016](decisions.md#d-0016-core-basic-map)). On the Audio Kit both readings of Figure 7 put MCLK on GPIO0 and the word clock on GPIO25. The 2026-11-27 passes on this kit showed the bit clock on GPIO27 and, once the ADC was powered, the word clock on GPIO25 ([hardware](hardware.md), [P-0012](pitfalls.md#p-0012-one-clock-master)).

The sample format is 16-bit stereo at 44.1 kHz or 48 kHz. This chip does not resample ([D-0006](decisions.md#d-0006-pcm)).

## Bluetooth

The phase 1 session is an A2DP source. AAC is used when the sink accepts MPEG-4 AAC LC. 44.1 kHz is tried first, then 48 kHz, each on its own endpoint. SBC is the other stream. One session opens one encoder. The 2026-11-28 `aac-heap` open is recorded in the roadmap ([P-0004](pitfalls.md#p-0004-sbc-first), [D-0006](decisions.md#d-0006-pcm), [D-0031](decisions.md#d-0031-aac-heap-probe), [roadmap](roadmap.md)). Phase 2 is an A2DP sink. The sink and the source are different modes, not two endpoints of one simultaneous session.

Pairing uses the screen. The listener activates one row, and that row's SSP confirm is accepted. Inquiry is not the picker ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen), [P-0066](pitfalls.md#p-0066-headset-confirm)).

## Seams

The screen posts a command. The bridge publishes one snapshot: mode, link, a short label, and the small status the home screen paints. PCM does not cross that seam ([D-0008](decisions.md#d-0008-seam)). GPIO numbers live in the board profile's Kconfig, not in the bridge's default file ([P-0011](pitfalls.md#p-0011-foreign-pins)).

## What this image runs

`app_main` logs the profile. On the Core Basic profile and on the Audio Kit profile it starts NVS and line to Bluetooth: the ES8388 ADC as I2S slave, an SBC A2DP source, the three face buttons, and the panel. It does not call `esp_wifi_init`. The Atom Lite profile does not open a bus. Phase 1 does not assign DOUT to I2S. On the Core the bottom-board lamps stay unclocked, and SCLK and DIN stay loaded until those parts are lifted ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). On the kit, DSDIN is held idle.
