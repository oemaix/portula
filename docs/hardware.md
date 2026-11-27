# Hardware

Status: baseline · 2026-11-25

Three targets are named. The vendor copies read for this page live under `docs/3rd-party/`. That directory is gitignored ([D-0015](decisions.md#d-0015-gitignore)). A pin in this file is a reading of those documents. It is not a Kconfig value until [D-0016](decisions.md#d-0016-core-basic-map), [D-0017](decisions.md#d-0017-a1s-kit), or [D-0018](decisions.md#d-0018-atom-codec) says so. Unset stays closed ([software](software.md)).

## Core Basic stack

The project name is the M5 Core Basic of the 2018 generation, stacked with Module Audio (SKU M144) and the M5GO Bottom (SKU A014). This is the original Core: a panel and three face buttons, not the Core2 and not M5GO Bottom2.

The electrical source in the tree is `M5-Core-Schematic_20171206.pdf`, M5Stack Core, revision A, drawn 2017-12-06. The current Basic page still links that sheet and also describes later units. Those are not the same board:

| | 2017-12-06 sheet | Basic page, later units |
| --- | --- | --- |
| SoC | ESP32-D0WDQ6 | ESP32-D0WDQ6-V3 |
| Flash | GD25Q32C, 4 MB. No PSRAM on the sheet | 16 MB flash, from 2020.6 |
| Panel | SPI panel, symbol M5-LCD. The 2019.7 note is the TN-to-IPS change | 320×240 IPS, ILI9342C |
| Cell | IP5306, capacity not on the sheet | 150 mAh until 2020.3, then 110 mAh |
| USB-UART | CP2104 on the 2017 sheet | CP2104 or CH9102 |

The Basic page lists the revisions. The bench PCB is marked 2018.03.

| Date | Change |
| --- | --- |
| 2017.7 | First release |
| 2018.2A | That PCB does not do USB-C to USB-C or USB-PD |
| 2019.7 | TN panel replaced by IPS. The vendor library from v0.2.8 corrects the inverted colors |
| 2020.3 | Cell changed from 150 mAh to 110 mAh |
| 2020.6 | Flash changed from 4 MB to 16 MB |

2018.03 is after 2018.2A and before 2019.7. A USB-C to USB-C link was tried on this board and it worked. The published refusal stays on the 2018.2A PCB. The picture looks like the TN panel, so the IPS color correction from 2019.7 does not belong on it ([P-0054](pitfalls.md#p-0054-core-basic-panel)). The revision table leaves this PCB at 4 MB flash, matching the GD25Q32C on the 2017 sheet, and at the 150 mAh cell. Neither figure is a reading of the chip mark or a weighed cell. The 2017 sheet remains the pin map ([P-0011](pitfalls.md#p-0011-foreign-pins)).

### Core, from the 2017 sheet

The face buttons are input-only ([P-0009](pitfalls.md#p-0009-input-only-gpio)). The red power control is the IP5306 key, not one of these three.

| Function | GPIO |
| --- | --- |
| Button A | 39 |
| Button B | 38 |
| Button C | 37 |
| Speaker DAC into the NS4148 | 25 |
| I2C SDA, SCL | 21, 22 |
| LCD MOSI, MISO, CLK, CS, DC, RST, backlight | 23, 19, 18, 14, 27, 33, 32 |
| TF card CS, shared SPI with the panel | 4, on 23, 19, 18 |

The panel is 320×240 TN. Landscape, with the buttons along the bottom, is MADCTL `0x08`. `0x68` puts the top row on the right ([P-0054](pitfalls.md#p-0054-core-basic-panel)). The speaker is the GPIO25 DAC and an NS4148. It does not use the M-Bus I2S pins ([P-0022](pitfalls.md#p-0022-speaker-and-codec)). Leave it off until a profile turns it on: it is a second output, and the pack current is unmeasured ([P-0020](pitfalls.md#p-0020-brownout)).

IP5306 is the onboard charger and 5 V boost. The sheet says its I2C address is 0x75. Grove port A is the same I2C pair, and its red wire is 5 V.

M-Bus positions the audio module uses. The 2017 sheet's names for GPIO12 and GPIO13 are not the fitted module. Side A of M144, read on this stack, is the right-hand column ([D-0016](decisions.md#d-0016-core-basic-map)).

| Bus pin | GPIO | Name on the 2017 sheet | M144 side A |
| --- | --- | --- | --- |
| 17, 18 | 21, 22 | I2C SDA, SCL | I2C SDA, SCL |
| 21 | 12 | I2S bit clock | LRCK, the word clock |
| 22 | 13 | I2S word clock | SCLK, the bit clock |
| 23 | 15 | I2S data out | DOUT |
| 24 | 0 | I2S master clock, and the boot strap | MCLK |
| 26 | 34 | I2S data in | DIN |

GPIO0 and GPIO12 are strap pins. GPIO12 high at reset selects 1.8 V flash. The sheet's note is to keep VDD_SDIO at 3.3 V.

### Module Audio, SKU M144

Schematic `M144_Module_Audio_schematic_v10.pdf`. Codec ES8388. A STM32G030F6P6 sits on the same I2C bus and owns jack detect, the CTIA/OMTP mux, the microphone enable, and three WS2812C lamps.

| Part | Role | I2C address |
| --- | --- | --- |
| ES8388 | ADC and DAC. Address is `001000` plus the AD0 strap. The product page states 0x10 | 0x10 |
| STM32G030F6P6 | Jack and lamps. The protocol allows a new address, saved in the module's flash | 0x33, unless rewritten |

Do not write that address, and do not write the module's flash, during bring-up. A flash write erases first and takes about 20 ms. The register sheet disagrees with itself: the headphone-insert bit and the CTIA/OMTP default are each stated both ways. Read the bit on the stack ([P-0053](pitfalls.md#p-0053-m144-register-sheet)).

The TRS jack is microphone only, into LIN1/RIN1. The TRRS jack is the headphone output, LOUT2/ROUT2, plus a microphone, LIN2/RIN2. CTIA and OMTP are the mux, not two GPIOs. There is no line-level input on this module ([P-0010](pitfalls.md#p-0010-jacks), [D-0014](decisions.md#d-0014-jacks)). Phase 1's 3.5 mm source on this stack is that microphone input.

This module has one switch. On the bench it is set to side A ([D-0016](decisions.md#d-0016-core-basic-map)). GPIO0 is a legal master-clock pin on this ESP32, so this stack is not the Atom Lite case ([P-0012](pitfalls.md#p-0012-one-clock-master)). One side still drives bit clock and word clock.

The ES8388 accepts 16-bit stereo at 44.1 kHz and 48 kHz as a slave when MCLK/LRCK is 256, 384, 512, 768, or 1024. The serial clock is normally 64 times the word clock. It can also be master. This image does not resample ([D-0006](decisions.md#d-0006-pcm)).

### M5GO Bottom, SKU A014

Schematic `A014_M5GO_Bottom_schematic.pdf`. Its cell is charged by a TP4057. The product page rates that cell at 500 mAh. On this stack that cell is the only one: the Core cell was removed ([D-0016](decisions.md#d-0016-core-basic-map)). Do not put the Core cell back in beside it ([P-0021](pitfalls.md#p-0021-parallel-cells)). The 150 mAh figure belongs to the removed Core cell.

The bottom board wires three loads onto the audio bus:

| Bus pin | GPIO on the Core sheet | Load on A014 |
| --- | --- | --- |
| 22 | 13 | Infrared LED |
| 23 | 15 | SK6812 data, ten lamps |
| 26 | 34 | MAX4466 microphone, through a 0 Ω resistor |

With side A fitted, those three loads are SCLK, DOUT, and DIN. The microphone amplifier drives GPIO34. Leaving the lamps and the infrared off does not lift the nets ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). LRCK on GPIO12 and MCLK on GPIO0 have no load from this bottom board. GPIO0 is still the boot strap. Port B is GPIO26 and GPIO36. Port C is GPIO16 and GPIO17. Grove red is 5 V.

### Still open on this stack

The face buttons are known. Which of them emits which action is [D-0020](decisions.md#d-0020-button-map). Scan I2C on the assembled stack before a driver trusts 0x75, 0x10, or 0x33 ([P-0013](pitfalls.md#p-0013-i2c)).

## ESP32-A1S kit

The kit on the bench is the Ai-Thinker ESP32-Audio-Kit V2.2. The module is the ESP32-A1S with the ES8388. Older kits with the same module name used an AC101. FCC ID 2AHMR-ESP32A1S is the module.

The board documents are `ESP32-Audio-Kit_V2.2_datasheet.pdf` (specification V1.1, 2021-06-30) and `ESP32-Audio-Kit_v2.2_schematic.pdf` (Altium, 2019-04-09, drawn by Jony, three sheets). The module specification V2.3 and the English start sheet sit beside them. This schematic is the pin map for this board ([P-0024](pitfalls.md#p-0024-a1s-pin-map)).

### Module

Original ESP32, Classic Bluetooth 4.2, ES8388, 64 Mbit PSRAM (8 MB). The kit specification states 4 MB SPI flash. The module supply is 3.0 V to 3.6 V, more than 500 mA. GPIO0 is pulled up and must be high for SPI boot. GPIO2 is pulled down and must be low to download. Figure 7 is a photograph of a schematic, and the same net is labeled twice. A second reading of that figure is kept beside the first. The profile takes neither until a test on this module ([P-0024](pitfalls.md#p-0024-a1s-pin-map), [D-0017](decisions.md#d-0017-a1s-kit)).

Both readings agree on four nets. ASDOUT is drawn on VDET_2, which is GPIO35 and is input-only.

| Codec net | ES8388 pin | GPIO, both readings |
| --- | --- | --- |
| MCLK | 1 | 0 |
| LRCK | 7 | 25 |
| DSDIN, into the DAC | 6 | 26 |
| ASDOUT, from the ADC | 8 | 35 |

Three nets carry two labels. The package names in the second reading are the ESP32 QFN48 pins 32K_XP, 32K_XN, and the pin marked GPIO27. 32K_XP is GPIO32. 32K_XN is GPIO33.

| Codec net | ES8388 pin | First label | Second label |
| --- | --- | --- | --- |
| SCLK, bit clock | 5 | GPIO5 | GPIO27 |
| SCL | 28 CCLK | GPIO23 | GPIO32 |
| SDA | 27 CDATA | GPIO18 | GPIO33 |

The first label puts the bit clock and I2C on KEY6, KEY5, and KEY4. The second label does not ([P-0055](pitfalls.md#p-0055-audio-kit-codec-pins)). GPIO0 is the boot strap on either reading. Do not hold it down while audio runs ([P-0052](pitfalls.md#p-0052-audio-kit-gpio0)).

A published board table uses the same split. Its column for marks 2957 and 3478 is the second label (bit clock 27, SDA 33, SCL 32). Its other ES8388 column is the first label (bit clock 5, SDA 18, SCL 23). The number 2957 is printed in both columns of that table, so the mark alone does not choose. Those numbers are silk on kits. They are not defined in the V2.3 specification. This board's mark is not recorded.

The same reading puts ES8388 pin 26, CE, at the midpoint of two 10 kΩ resistors toward AVCC. In I2C mode CE is the address bit AD0. A midpoint is not a logic level to copy. The address stays `001000` plus AD0 until that node is measured. The figure also shows pull-ups on SCL and SDA. Their exact values were not clear enough to keep.

### Kit, from the V2.2 schematic and V1.1

The kit has no panel. J1 is the stereo line input (LINEINL, LINEINR). J2 is the headphone output (HPOUTL, HPOUTR). The jack switch on J2 is GPIO39, which is input-only. Two onboard microphones feed the codec's microphone inputs. They are not J1 ([P-0010](pitfalls.md#p-0010-jacks), [D-0014](decisions.md#d-0014-jacks)).

Two speaker amplifiers take the codec's speaker pair, one channel each. Both control pins sit on the net ShutDown, which is GPIO21. The headphone jack is the codec headphone output and does not go through those amplifiers. The specification rates the speaker outputs at 3 W. The parameter table also lists a TF card up to 64 GB, a 3.7 V cell, and 5 V at up to 2 A with charging. The supply row is 4.7 V to 5.3 V, more than 1 A. Section 7.1 allows feeding the UART socket and the power socket together. The I/O table lists 12 mA as the maximum pin current. Those are ratings, not a measured rail current ([P-0020](pitfalls.md#p-0020-brownout)).

The TF socket, when the DIP switch selects it:

| TF signal | GPIO |
| --- | --- |
| CLK | 14 |
| CMD | 15 |
| DATA0 | 2 |
| DATA1 | 4 |
| DATA2 | 12 |
| DATA3 | 13 |
| Card detect | 34 |

GPIO34 is input-only. Card detect and the I2S data pin of another board are not the same net ([P-0011](pitfalls.md#p-0011-foreign-pins)).

Six keys, no external pull-up. Enable the internal pull-up to read them. GPIO36 is input-only.

| Key | GPIO |
| --- | --- |
| KEY1 | 36 |
| KEY2 | 13 |
| KEY3 | 19 |
| KEY4 | 23 |
| KEY5 | 18 |
| KEY6 | 5 |

The schematic's DIP switch matches table 9 of V1.1. ON connects that function. Two ON positions on one GPIO short the two functions. Position 4 is GPIO13 to JTAG MTCK. A scratch note had listed MTCK under IO15. This sheet does not.

| Position | ON connects |
| --- | --- |
| 1 | GPIO13 to KEY2 |
| 2 | GPIO13 to TF DATA3 |
| 3 | GPIO15 to TF CMD |
| 4 | GPIO13 to JTAG MTCK |
| 5 | GPIO15 to JTAG MTDO |

KEY2 is present only while position 1 is the one GPIO13 position that is ON. Phase 1 does not need the card, so GPIO13 can stay on KEY2.

The JTAG header is MTDO on GPIO15, MTCK on GPIO13, MTDI on GPIO12, MTMS on GPIO14. The other headers carry GPIO21, GPIO22, GPIO19, GPIO23, GPIO18, GPIO5, and RXD0, TXD0, reset, GPIO0. The datasheet's 14-pin list is GND, IO0, reset, TX0, RX0, 3.3 V, 3.3 V, IO21, IO22, IO19, IO23, IO18, IO5, GND. KEY3 through KEY6, and the amplifier control, use those pins. LED4 is GPIO22. LED5 is GPIO19. The added screen uses the pins this test leaves free ([D-0026](decisions.md#d-0026-audio-kit-screen)).

Two Micro-USB sockets: one is the UART, one is power. The power sheet has one cell and a charger whose pins are TEMP, PROG, CHRG, and STDBY. Charge and standby each have a lamp. That cell is the pack on this board ([P-0021](pitfalls.md#p-0021-parallel-cells)).

The parameter table prints 82×37 mm. The difference table prints 82×73 mm for both the onboard-antenna board and the IPEX board.

### Screen

The added panel is the Waveshare 2.4inch LCD Module ([D-0026](decisions.md#d-0026-audio-kit-screen)). The controller datasheet is the ILI9341, V1.05. The wiki spells that part IL9341. The glass is 240×320. This UI uses it rotated to 320×240, the same grid as the Core ([ui design](ui-design.md)). The module is 70.5×43.3 mm. The active area is 36.72×48.96 mm.

The schematic has no level translator. VCC at 3.3 V makes the logic 3.3 V. VCC at 5 V makes the logic 5 V ([P-0057](pitfalls.md#p-0057-waveshare-logic-level)). The kit header supplies 3.3 V. The interface is 4-wire SPI, mode 0, write only. The panel's data-out pin is not wired to the connector.

J1, and the wiki's cable table, use this order. J2 is the other 8-pin socket of the same nets.

| Pin | Signal | Role |
| --- | --- | --- |
| 1 | VCC | Supply |
| 2 | GND | Ground |
| 3 | DIN | SPI data into the panel |
| 4 | SCK | SPI clock |
| 5 | CS | Chip select, active low |
| 6 | DC | Low is a command, high is pixel data |
| 7 | RST | Reset. Low while power comes up, then high |
| 8 | BL | Backlight |

The Raspberry Pi, STM32, and Arduino columns on the wiki are those boards' examples ([P-0011](pitfalls.md#p-0011-foreign-pins)).

BL drives an NPN base through 1 kΩ. A 10 kΩ resistor holds that base at VCC, so an open BL pin leaves the backlight on. The emitter is ground. The collector sinks four LED cathodes, each through 39 Ω. The LED current comes from VCC. High on BL turns the backlight on. PWM on BL is how this module dims. The module has no touch controller.

One panel may hold CS low. The clock stays idle until a transfer. RST is still low at power-up. Which kit GPIO drives DIN, SCK, DC, and BL, and whether CS and RST are driven or held, is the open assignment.

### Still open on this kit

The Figure 7 label and the GPIO assignment for the Waveshare module are still open. That test, and a run of line-to-Bluetooth and Bluetooth-to-the-jack on this board, are the last step of phase 2 ([D-0017](decisions.md#d-0017-a1s-kit), [D-0003](decisions.md#d-0003-boards)). The working key map, not a final one, is KEY1 Previous, KEY3 Activate with a long press as Back, and KEY5 Next ([D-0020](decisions.md#d-0020-button-map)). KEY5 is GPIO18. One Figure 7 label uses that pin as SDA. GPIO5 is KEY6, and the other open question is whether GPIO5 is the bit clock. The map follows whichever label a test on this module confirms. The active level of the amplifier CTRL pin is the part's own pin, and the sheet only names the net ShutDown.

## Atom Lite stack

Not the first hardware. The vendor page agrees with the constraints already kept from the 2026-11-01 check:

- ESP32-PICO-D4, 4 MB flash, 520 KB SRAM. The page does not list PSRAM.
- Header pins G19, G21, G22, G23, G25, G33. Grove is GND, 5 V, G26, G32. Grove red is 5 V ([P-0026](pitfalls.md#p-0026-grove-5-v)).
- Button G39, RGB LED G27, infrared G12. The vendor I2C row is SCL on G21 and SDA on G25.
- Original ESP32 master clock only from GPIO0, GPIO1, and GPIO3. None of those is on this header, so a codec that needs a master clock gets it from the middle board, and the ESP32 is the I2S slave ([P-0012](pitfalls.md#p-0012-one-clock-master)).

The Atomic Battery Base is a separate pack: 3.7 V, 200 mAh, boosted to 5 V at up to 300 mA. The switch selects boost or charge, not both. Battery sense is a 1 MΩ / 1 MΩ divider onto GPIO33. The vendor formula is cell voltage = 2 × the pin voltage at 12-bit full scale against 3.3 V. That formula is not a measured runtime ([D-0022](decisions.md#d-0022-power-and-enclosure)).

A PCM1808 can sample a jack. It cannot play one ([P-0023](pitfalls.md#p-0023-adc-only), [D-0018](decisions.md#d-0018-atom-codec)).

## Shared

Classic Bluetooth exists on the original ESP32 and not on the S3 or the C and H series ([P-0003](pitfalls.md#p-0003-classic-bluetooth)). The 2017 Core sheet has no PSRAM, and the 2018.03 bench PCB is still on the 4 MB side of the 2020.6 change. The Audio Kit datasheet V1.1 states 4 MB flash and 64 Mbit PSRAM. The Atom Lite page lists 4 MB flash and no PSRAM. AAC still waits for the phase 2 memory record on that board: free heap, minimum free heap, and the largest free block after Bluetooth is up ([P-0004](pitfalls.md#p-0004-sbc-first), [roadmap](roadmap.md)). Flash size stays out of `sdkconfig.defaults` until the selected profile names the part on the bench. The IDF default of 2 MB is not a measurement.

## Documents

Stored under `docs/3rd-party/`. Not in git.

| File | What it is |
| --- | --- |
| `ai-thinker/ESP32-A1S_Specification_V2.3.pdf` | Module specification, 2021-06-09 |
| `ai-thinker/ESP32-Audio-Kit_V2.2_datasheet.pdf` | Kit specification V1.1, 2021-06-30 |
| `ai-thinker/ESP32-Audio-Kit_v2.2_schematic.pdf` | Kit schematic, 2019-04-09, the board on the bench |
| `ai-thinker/ESP32-Audio-Kit_instruction.pdf` | English start sheet for the kit |
| `everest/ES8388.pdf` | ES8388 datasheet, revision 5, July 2018 |
| `m5stack/M5-Core-Schematic_20171206.pdf` | Core schematic, 2017-12-06 |
| `m5stack/M144_Module_Audio_schematic_v10.pdf` | Module Audio schematic |
| `m5stack/M144_I2C_protocol.pdf` | STM32 register sheet, 2026-08-11 |
| `m5stack/A014_M5GO_Bottom_schematic.pdf` | M5GO Bottom schematic |
| `m5stack/ILI9342C.pdf` | Panel controller named for the later Basic |
| `m5stack/IP5306_REG_V1.4.pdf` | IP5306 register note |
| `waveshare/2.4inch_LCD_Module_Sch.pdf` | Waveshare 2.4inch LCD Module schematic |
| `waveshare/ILI9341_DS.pdf` | ILI9341 datasheet, V1.05, 2010-12-27 |

The pages those files came from:

- [Basic, SKU K001](https://docs.m5stack.com/en/core/Basic)
- [M5GO Bottom, SKU A014](https://docs.m5stack.com/en/base/Base_M5GO_Bottom)
- [Module Audio, SKU M144](https://docs.m5stack.com/en/module/Module_Audio)
- [Atom Lite, SKU C008](https://docs.m5stack.com/en/core/Atom-Lite)
- [Atomic Battery Base, SKU A151](https://docs.m5stack.com/en/atom/Atomic_Battery_Base)
- [Waveshare 2.4inch LCD Module](https://www.waveshare.com/wiki/2.4inch_LCD_Module)
