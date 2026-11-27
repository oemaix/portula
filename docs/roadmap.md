# Roadmap

Status: phase 1 in the tree · 2026-11-25

The image implements phase 1 on the Core Basic profile. The Audio Kit and Atom Lite profiles still log and leave their buses closed. Porta and Postern stay halted. Their Bluetooth and shell lessons are in [pitfalls](pitfalls.md) and [decisions](decisions.md). Their firmware is not imported.

## Phase 1

Line in to one A2DP sink, SBC, on the Core Basic stack, with the screen that shows the link and picks a device. The vendor sheets and the bench switch are read in [hardware](hardware.md). Codec bring-up still has to lift the M5GO Bottom loads on SCLK, DOUT, and DIN ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). The bench is considering removing that bottom ([D-0030](decisions.md#d-0030-core-pack)). The Audio Kit stays closed in this phase ([D-0003](decisions.md#d-0003-boards)).

## Phase 2

A2DP sink to the 3.5 mm output on the Core Basic, as its own mode. This phase needs a DAC on the chosen codec. An ADC-only part does not satisfy it ([P-0023](pitfalls.md#p-0023-adc-only)).

This phase records the memory test and the AAC assessment ([P-0004](pitfalls.md#p-0004-sbc-first), [D-0006](decisions.md#d-0006-pcm)). After the Bluetooth stack is up, on that board, write down the free heap, the minimum free heap, and the largest free block. SBC has to have passed on that board first. The Audio Kit datasheet's 64 Mbit of PSRAM is not this record. AAC is assessed against those three numbers. A linked AAC encoder is not a passed session. AAC stays a second endpoint beside SBC and is not registered before the record is in the spec ([P-0006](pitfalls.md#p-0006-external-codec)).

The last step is on the ESP32-Audio-Kit V2.2. The screen is the Waveshare 2.4inch LCD Module ([D-0026](decisions.md#d-0026-audio-kit-screen)). I2C and the bit clock are recorded, and the cable is in [hardware](hardware.md). ASDOUT is GPIO35. What remains is the panel driver accepting CS held at ground on this 4-wire link, and a run of line-to-Bluetooth and Bluetooth-to-the-jack on the kit ([D-0017](decisions.md#d-0017-a1s-kit), [P-0084](pitfalls.md#p-0084-cs-tied-low)).

## Phase 3

One AirPlay or DLNA stream played on the 3.5 mm output, on the same two boards, as its own mode. Portula is the renderer. The protocol is open ([D-0025](decisions.md#d-0025-network-renderer)). Wi-Fi replaces Bluetooth for that mode ([P-0002](pitfalls.md#p-0002-one-radio)). The session stays inside the PCM contract ([D-0006](decisions.md#d-0006-pcm), [P-0050](pitfalls.md#p-0050-renderer-before-sender)). This phase uses the DAC that phase 2 already requires.

## Phase 4

Line in sent to an AirPlay or DLNA listener. Portula is the sender. The protocol is open ([D-0019](decisions.md#d-0019-network-sender)). Wi-Fi replaces Bluetooth for that mode. They are not combined ([P-0002](pitfalls.md#p-0002-one-radio)).

## Atom Lite

Not a numbered phase. It starts when the middle board exists. That board has to feed the ESP32 as I2S slave and has to include a DAC before phase 2 can be claimed on it ([D-0018](decisions.md#d-0018-atom-codec)). The one-button grammar maps the existing actions. It does not add a second UI model.

## Standing rule

A later phase does not land early ([P-0015](pitfalls.md#p-0015-phase-creep)).
