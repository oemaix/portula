# Hardware

Status: baseline · 2026-11-23

Three targets are named. Electrical maps for the first two are not decided. The Atom Lite notes from 2026-11-01 stay a candidate. A pin number in this file is a candidate until [D-0016](decisions.md#d-0016-core-basic-map), [D-0017](decisions.md#d-0017-a1s-kit), or [D-0018](decisions.md#d-0018-atom-codec) says otherwise.

## Core Basic stack

The project name is the M5 Core Basic dated 2018.3, stacked with M5 Audio and the M5 GO Bottom. This is the original M5Stack generation: a panel and three face buttons, not the Core2 touchscreen and not M5GO Bottom2.

Unchecked, and blocking a pin assignment:

- The exact module, flash size, and whether PSRAM is fitted.
- Button GPIOs.
- Which I2S peripheral the panel, the speaker, and M5 Audio use. The board speaker and the module codec stay off together until that map shows two peripherals ([P-0022](pitfalls.md#p-0022-speaker-and-codec)).
- I2C addresses on the assembled stack. Scan before adding a device ([P-0013](pitfalls.md#p-0013-i2c)).
- Which cell is the pack. The GO Bottom and a cell inside the Core are not tied together ([P-0021](pitfalls.md#p-0021-parallel-cells)).

M5 Audio, as used on Porta, is not a symmetric pair of jacks. The TRS jack is the microphone input. The TRRS jack is the headphone output, CTIA or OMTP. Treat that as a hypothesis for this stack and confirm the codec mux before phase 1 selects an input ([P-0010](pitfalls.md#p-0010-jacks), [D-0014](decisions.md#d-0014-jacks)). Do not copy Core2 GPIO numbers onto this bus ([P-0011](pitfalls.md#p-0011-foreign-pins)).

## ESP32-A1S kit

The kit is the class described in the XDA note [ESP32-A1S](https://www.xda-developers.com/esp32-a1s-most-underrated-esp32-board/). No datasheet is in this tree, and none was identified when the target was chosen. Public writeups of that module class often name an on-module codec. This suite does not treat that name as a pin map, a jack wiring, a flash size, or an I2C address ([P-0024](pitfalls.md#p-0024-a1s-pin-map)).

The added screen is I2C or SPI. The controller is not chosen ([D-0017](decisions.md#d-0017-a1s-kit)). Buttons on the kit are required by the UI and are not listed yet.

## Atom Lite stack

Not the first hardware. The 2026-11-01 scratch fit check is `tmp/design-notes/portula-introduction.md`. It decided nothing. The constraints that later work still has to respect:

- The computer is an ESP32-PICO-D4, 4 MB flash, 520 KB SRAM, no PSRAM.
- The original ESP32 drives an I2S master clock only from GPIO0, GPIO1, and GPIO3. None of those are on the Atom Lite header, so a codec that needs a master clock gets it from an oscillator on the middle board, and the ESP32 is the I2S slave.
- Brought-out pins named in that check are G19, G21, G22, G23, G25, and G33, plus the Grove port GND, 5 V, G26, and G32. The button is G39, the RGB LED is G27, and the infrared LED is G12. Those three stay on the module. Grove red is 5 V and does not land on a GPIO ([P-0026](pitfalls.md#p-0026-grove-5-v)).
- The battery base in that check is the Atomic Battery Base, 3.7 V, 200 mAh, boosted to 5 V at up to 300 mA. The runtime table there is calculated, not measured ([D-0022](decisions.md#d-0022-power-and-enclosure)).
- A PCM1808 can sample the jack. It does not play a jack. Phase 2 needs a DAC, so that ADC-only board is not the Atom Lite codec ([P-0023](pitfalls.md#p-0023-adc-only), [D-0018](decisions.md#d-0018-atom-codec)).

## Shared

Classic Bluetooth exists on the original ESP32 and not on the S3 or the C and H series ([P-0003](pitfalls.md#p-0003-classic-bluetooth)). Flash size stays out of `sdkconfig.defaults` until the selected profile names a part. The IDF default of 2 MB is not a measurement.
