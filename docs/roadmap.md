# Roadmap

Status: phase 1 and phase 2 in the tree · 2026-12-01

The image implements phase 1 and phase 2 on the Core Basic profile and on the Audio Kit profile. Atom Lite still logs and leaves its buses closed. Porta and Postern stay halted. Their Bluetooth and shell lessons are in [pitfalls](pitfalls.md) and [decisions](decisions.md). Their firmware is not imported.

## Phase 1

Line in to one A2DP sink on the Core Basic stack, with the screen that shows the link and picks a device. The Audio Kit profile runs that same path. The stream is AAC when the sink accepts MPEG-4 AAC LC at 44.1 kHz or 48 kHz, and SBC otherwise ([D-0006](decisions.md#d-0006-pcm)). The vendor sheets and the bench switch are read in [hardware](hardware.md). Codec bring-up still has to lift the M5GO Bottom loads on SCLK, DOUT, and DIN ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). The bench is considering removing that bottom ([D-0030](decisions.md#d-0030-core-pack)). Atom Lite stays closed ([D-0003](decisions.md#d-0003-boards)).

## Phase 2

A2DP sink to the 3.5 mm output, as its own mode, on the Core Basic profile and on the Audio Kit profile. The offer is the phase 1 offer: MPEG-4 AAC LC at 44.1 kHz, the same codec at 48 kHz, and SBC. The source and the sink are not one session ([P-0094](pitfalls.md#p-0094-sink-role)). This phase needs a DAC on the chosen codec. An ADC-only part does not satisfy it ([P-0023](pitfalls.md#p-0023-adc-only)).

This phase records the memory test and the AAC assessment ([P-0004](pitfalls.md#p-0004-sbc-first), [D-0006](decisions.md#d-0006-pcm)). SBC has passed on the Core Basic. During an earlier stream the diagnostics read a free heap moving through the 140000s, a minimum of 140116, and a largest block of 110592. The Audio Kit datasheet's 64 Mbit of PSRAM is not this record. Those three numbers are the watermark with the SBC encoder already open.

On 2026-11-28 the `aac-heap` pass ran on the first SBC stream of the probe image ([D-0031](decisions.md#d-0031-aac-heap-probe)). Before the open the log read free 145868, minimum 145864, largest 110592. The open returned ok: free 91656, minimum 91620, largest 90112, input 4096, output 1736. One silent frame returned ok: free 85744, minimum 81368, largest 81920, 371 bytes. After close the log read free 145672, minimum 81352, largest 110592. The largest block was 110592 again. The minimum stays 81352 for the rest of that boot. The same boot logged `pcm peak 396`. The source now registers that encoder beside SBC. A linked encoder is not a passed session ([P-0006](pitfalls.md#p-0006-external-codec), [P-0086](pitfalls.md#p-0086-aac-source)).

The last step is on the ESP32-Audio-Kit V2.2. The screen is the Waveshare 2.4inch LCD Module ([D-0026](decisions.md#d-0026-audio-kit-screen)). I2C, the bit clock, and the cable are assigned in the profile ([D-0017](decisions.md#d-0017-a1s-kit), [hardware](hardware.md)). ASDOUT is GPIO35. The sink mode is in this image. What remains is a heard run of line-to-Bluetooth and Bluetooth-to-the-jack.

## Phase 3

One AirPlay or DLNA stream played on the 3.5 mm output, on the same two boards, as its own mode. Portula is the renderer. The protocol is open ([D-0025](decisions.md#d-0025-network-renderer)). Wi-Fi replaces Bluetooth for that mode ([P-0002](pitfalls.md#p-0002-one-radio)). The session stays inside the PCM contract ([D-0006](decisions.md#d-0006-pcm), [P-0050](pitfalls.md#p-0050-renderer-before-sender)). This phase uses the DAC that phase 2 already requires.

## Phase 4

Line in sent to an AirPlay or DLNA listener. Portula is the sender. The protocol is open ([D-0019](decisions.md#d-0019-network-sender)). Wi-Fi replaces Bluetooth for that mode. They are not combined ([P-0002](pitfalls.md#p-0002-one-radio)).

## Atom Lite

Not a numbered phase. It starts when the middle board exists. That board has to feed the ESP32 as I2S slave and has to include a DAC before phase 2 can be claimed on it ([D-0018](decisions.md#d-0018-atom-codec)). The one-button grammar maps the existing actions. It does not add a second UI model.

## Later

A settings row that puts the board into a low-power state is open ([D-0032](decisions.md#d-0032-standby)). The current drawn in that state is part of the power measurement ([D-0022](decisions.md#d-0022-power-and-enclosure)). The ES8388 power-down figure is not that current ([P-0089](pitfalls.md#p-0089-sleep-current)). This does not land in phase 1 ([P-0015](pitfalls.md#p-0015-phase-creep)).

## Standing rule

A later phase does not land early ([P-0015](pitfalls.md#p-0015-phase-creep)).
