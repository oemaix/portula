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

Register 0x00 on that STM32 is the microphone switch: 0 closes it, 1 opens it, and the sheet's default is 1. The image writes 1 when a read is not 1. It leaves the STM32 I2C address and the flash save register alone. A flash write erases first and takes about 20 ms. The register sheet disagrees with itself: the headphone-insert bit and the CTIA/OMTP default are each stated both ways. Read the bit on the stack ([P-0053](pitfalls.md#p-0053-m144-register-sheet)).

The TRS jack is microphone only, into LIN1/RIN1. The TRRS jack is the headphone output, LOUT2/ROUT2, plus a microphone, LIN2/RIN2. CTIA and OMTP are the mux, not two GPIOs. There is no line-level input on this module ([P-0010](pitfalls.md#p-0010-jacks), [D-0014](decisions.md#d-0014-jacks)). Phase 1's 3.5 mm source on this stack is that microphone input.

ES8388 Rev 5.0 register 4 is DAC power, default `1100 0000`. Bit 7 powers down the left DAC. Bit 6 powers down the right DAC. Bit 5 enables LOUT1, bit 4 ROUT1, bit 3 LOUT2, and bit 2 ROUT2. A 0 on an output bit leaves that output off. The probe write `0x00` powers both DACs and leaves every output off. The line-in sequence leaves this register at `0xC0`. Playback on this stack writes `0x0C`: both DACs up, LOUT2 and ROUT2 on, LOUT1 and ROUT1 off. The GPIO25 speaker stays off ([P-0022](pitfalls.md#p-0022-speaker-and-codec)). After MCLK and LRCK are running, playback releases register 2 as `0x00`. The line-in release `0x55` leaves the DAC digital block, its state machine, its DLL, and its reference down ([P-0095](pitfalls.md#p-0095-dac-release)).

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

With A014 fitted, the Soundwear played a continuous noise. The noise stopped after that bottom was removed. The bench is considering a different pack. The profile still names A014 until that choice closes ([D-0030](decisions.md#d-0030-core-pack)). USB powers this Core with the bottom off.

### Replacement pack, not chosen

Two sheets were read on 2026-11-28. Neither board is fitted. Both put their cell on bus pin 30, the Core's battery pin, and neither sheet has its own charger. The Core's IP5306 remains the charger. The Core cell stays out while either board is fitted ([P-0021](pitfalls.md#p-0021-parallel-cells)).

`Sch_BOTTOM_v1.1.pdf`, Base Bottom v1.1, SKU C001-C2. The product page rates the cell at 110 mAh. The cell connector is J2, through the switch, onto pin 30. GPIO0, GPIO12, GPIO13, GPIO15, and GPIO34 are broken out to the side headers. The sheet does not connect those nets to a part.

`SCH_Base_Dual_16340_v0.2.pdf`, Base Dual 16340, SKU A179, drawn 2025-11-17. Two 16340 cells sit in parallel on that same pin 30. The product page rates each cell at 700 mAh. A DW01A protects them. An INA226AIDGSR on GPIO21 and GPIO22 is marked address 0x45. Grove port B is GPIO26 and GPIO36. Grove port C is GPIO16 and GPIO17. GPIO0, GPIO12, GPIO13, GPIO15, and GPIO34 are not tied to a part on this sheet. The page lists 33.41 mA with the switch on and no host. That figure is not a measured runtime ([P-0020](pitfalls.md#p-0020-brownout)).

Module13.2 Battery (SKU M120, 1500 mAh on the product page) and Module Battery (750 mAh on its page) are middle modules. Their schematics are not in this tree. The M120 page's own discharge test removed the M5GO cell. M5GO Bottom2 and Bottom3 belong to the Core2 and the CoreS3. The Atomic Battery Base senses on GPIO33, which is the panel reset on this Core ([P-0083](pitfalls.md#p-0083-replacement-pack)).

### Still open on this stack

The face buttons are A back, B next, and C open ([ui design](ui-design.md#actions)). Scan I2C on the assembled stack before a driver trusts 0x75, 0x10, or 0x33 ([P-0013](pitfalls.md#p-0013-i2c)).

## ESP32-A1S kit

The kit on the bench is the Ai-Thinker ESP32-Audio-Kit V2.2. The module is the ESP32-A1S with the ES8388. Older kits with the same module name used an AC101. FCC ID 2AHMR-ESP32A1S is the module.

The board documents are `ESP32-Audio-Kit_V2.2_datasheet.pdf` (specification V1.1, 2021-06-30) and `ESP32-Audio-Kit_v2.2_schematic.pdf` (Altium, 2019-04-09, drawn by Jony, three sheets). The module specification V2.3 and the English start sheet sit beside them. This schematic is the pin map for this board ([P-0024](pitfalls.md#p-0024-a1s-pin-map)).

### Module

Original ESP32, Classic Bluetooth 4.2, ES8388, 64 Mbit PSRAM (8 MB). The ESP32 on this kit is chip revision v3.1, from the 2026-11-27 boot log. The same log reads the flash as 8192k. The kit specification states 4 MB SPI flash. The Audio Kit image header follows the boot reading, 8 MB. The module supply is 3.0 V to 3.6 V, more than 500 mA. GPIO0 is pulled up and must be high for SPI boot. GPIO2 is pulled down and must be low to download. Figure 7 is a photograph of a schematic, and the same net is labeled twice. A second reading of that figure is kept beside the first. The bench pass on 2026-11-27 selected the second label for I2C. The profile uses that label ([D-0017](decisions.md#d-0017-a1s-kit), [P-0024](pitfalls.md#p-0024-a1s-pin-map)).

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

The same reading puts ES8388 pin 26, CE, at the midpoint of two 10 kΩ resistors, one toward AVCC and one toward AGND. AVCC on that sheet is the 3.3 V analog rail, so the drawn voltage is half of AVCC. ES8388 Rev 5.0 names that pin "control select or device address selection". In 2-wire mode CE, CCLK, and CDATA are AD0, SCL, and SDA, and the address is `001000` plus AD0. A high-to-low edge on CE selects SPI. A steady level leaves the chip in 2-wire. The Rev 5.0 text does not publish a high or low threshold for this pin. A midpoint is not a logic level to copy onto a GPIO. The figure also shows pull-ups on SCL and SDA. Their exact values were not clear enough to keep. On this kit the bus answered `0x10` and did not answer `0x11`, and the later readback matched the bytes just written, so the chip took AD0 as 0 and stayed in 2-wire. The CE node was not metered. The probe line `CE is not measured` says that.

### Bench reading, 2026-11-27

The pin probe in [operations](operations.md) ran on this kit. The boot log names ESP32 chip revision v3.1. The flash line says `generic` and 8192k. `generic` means the JEDEC ID was not in the driver's table. The size in that line is the one the Audio Kit image uses: the header is 8 MB, set in `boards/audio-kit/sdkconfig.defaults`. The probe header is the same size. V1.1 states 4 MB. The Core Basic image does not take this size ([P-0024](pitfalls.md#p-0024-a1s-pin-map)).

| Pair | SDA | SCL | Module pull-ups only | Internal pull-up assist |
| --- | --- | --- | --- | --- |
| First label | 18 | 23 | 0 ACK, transfers timed out | 0 ACK |
| Second label | 33 | 32 | ACK `0x10` | ACK `0x10` |

The second pair answered with the internal pull-ups left off, so that pair already has pull-ups. The first pair does not. The result line names `figure7-second`.

A later pass on the same day clocked GPIO27 and then GPIO5, with MCLK on GPIO0, LRCK on GPIO25, and DIN on GPIO35. Each trial returned 768 samples, every one of them 0, with no timeout. That is inconclusive. Exact zero is what GPIO35 does when the codec is not shifting, and it is also what an unselected analog input does. J1 had no tone during that pass. Neither pin is selected.

A following pass read register `0x09` as `0x88` and register `0x0C` as `0x0C`, then clocked the same two pins while a line-level player at full volume fed J1. J1 is LINEINL and LINEINR. On the V2.2 module symbol those nets are pin 22 and pin 21. Each trial was again 768 samples, all zero, no timeout. The result line is `bclk result: inconclusive. Both candidates are exact zero.` Register 10 in that sequence is `0x00`, which Rev 5.0 defines as LINPUT1 and RINPUT1. The line jack and that input select are separate facts. Neither bit-clock pin is selected.

A later pass the same day wrote register 10 as `0x00` and then `0x50`. Both values read back. `0x50` is LINPUT2 and RINPUT2. Register 3 read back `0x00` on every trial. Each of the four trials returned 768 samples, all zero, no timeout. GPIO35 stayed low for the whole capture. The ESP32 filled those buffers from its own clocks, so a low DIN is what the log shows. Neither input produced samples.

The same image then wrote register 8 as `0x80` and read it back. That is the Rev 5.0 default: the serial port is master, and the codec derives its bit clock and its word clock from MCLK. The ESP32 drove only MCLK on GPIO0. GPIO27 changed 30654 times and finished at 0. GPIO5 changed 0 times and stayed at 1. GPIO25 changed 0 times and stayed at 1. The result line is `master result: GPIO27 is toggling. GPIO5 is not.` Register 13 in that sequence is `0x02`, which Rev 5.0 defines as an MCLK/LRCK ratio of 256, the same ratio the ESP32 was generating. Register 0 in that sequence is `0x16`, so LRCM is 0, and register 3 was still the default `0xFC`. Rev 5.0 disables ALRCK while both ADCs are powered down, and disables DLRCK while both DACs are powered down. The package has one LRCK pin. GPIO25 staying at 1 in that listen does not name the pin. After register 8 was restored to `0x00`, the sample trials clocked GPIO27 as the bit clock and GPIO25 as the word clock and again read 768 zeros on GPIO35. The bit clock on this kit is GPIO27. That listen does not name the word clock.

A later pass the same day cleared register 3 before the count and read it back as `0x00`. The DAC stayed down. GPIO27 changed 30661 times and finished at 0. GPIO5 changed 0 times and stayed at 1. GPIO25 changed 682 times and finished at 1. The result lines are `master result: GPIO27 is toggling. GPIO5 is not.` and `word result: GPIO25 is toggling.` The second count, with the DACs powered, did not run. The word clock on this kit is GPIO25. The same image then ran the four sample trials and again read 768 zeros on GPIO35. Those trials still clocked GPIO5, and a zero DMA sample is a low bit. GPIO35 idles low, so that capture is not an edge count of ASDOUT ([P-0064](pitfalls.md#p-0064-asdout-samples)).

A later image counted edges on GPIO35 while the ESP32 drove BCLK on GPIO27 and LRCK on GPIO25. Register 11 read back `0x02` after a write of `0x00`. That is the Rev 5.0 default, and bit 2, TRI, is clear in it, so the sheet still calls ASDOUT the normal output. Register 15 read back `0x20` after a write of `0x30`. That is its default, and bit 2, ADCMute, is clear. On LINPUT1, GPIO35 changed 0 times and stayed at 0, GPIO27 changed 84659 times, and GPIO25 changed 2655 times. The result line is `asdout result: GPIO35 stayed still while GPIO27 and GPIO25 ran.` That count left register 2 at the table's hold value `0xF3` and left register 43 at its default. The serial port was still in reset, and the ADC word clock was still the separate one ([P-0065](pitfalls.md#p-0065-asdout-level), [P-0077](pitfalls.md#p-0077-same-lrck), [P-0082](pitfalls.md#p-0082-level-retry)). The LINPUT2 count showed 0 edges on GPIO27 and GPIO25, so that pass did not clock the pins. The same boot's codec-master listen left GPIO25 at 1 with the ADC up and again with the DACs up. That does not replace the 682-edge reading. The profile symbols stay unset.

After that line, KEY1 through KEY6 were pressed one at a time. Each pin sat at 1, fell to 0 while held, and returned to 1. That is the V2.2 key table, and a press is level 0. GPIO36 was read with its internal pull-up left off, and it still returned to 1. J2's switch stayed at 1. No plug was inserted in the headphone jack during this log.

On 2026-11-28 the same probe read register 43 as `0x80` and register 2 as `0x55`, with register 3 `0x00`, register 14 `0x00`, and registers 15, 16, and 17 `0x00`. Register 11 again read `0x02` after a write of `0x00`. On LINPUT1, GPIO35 changed 15329 times and finished at 1, GPIO27 changed 59979 times and finished at 1, and GPIO25 changed 1889 times and finished at 0. The capture was 768 samples, 755 of them changed, no timeout, low −23822, high 26229. On LINPUT2, GPIO35 changed 12526 times and finished at 1, GPIO27 changed 59974 times and finished at 1, and GPIO25 changed 1889 times and finished at 0. The capture was 768 samples, 767 of them changed, no timeout, low −32768, high 32767. The result line is `asdout result: GPIO35 is toggling.` ASDOUT on this kit is GPIO35. The same boot printed `master result: GPIO27 is toggling. GPIO5 is not.` and `word result: GPIO25 is toggling.`

### Kit, from the V2.2 schematic and V1.1

The kit has no panel. J1 is the stereo line input (LINEINL, LINEINR). J2 is the headphone output (HPOUTL, HPOUTR). The jack switch on J2 is GPIO39, which is input-only. Two onboard microphones feed the codec's microphone inputs. They are not J1 ([P-0010](pitfalls.md#p-0010-jacks), [D-0014](decisions.md#d-0014-jacks)).

Two speaker amplifiers take the codec's speaker pair, one channel each. The parts on this board are NS4150C. Both CTRL pins sit on the net ShutDown, which is GPIO21. CTRL low shuts the amplifier down. The headphone jack is the codec headphone output and does not go through those amplifiers. The V2.2 schematic names the module pins HPOUTL, HPOUTR, SPOL, and SPOR. It does not show the ES8388 nets inside the module. Rev 5.0 calls LOUT1 the headphone output (`hpLout1` in register 51) and LOUT2 the speaker output (`spkLout2` in register 52). Playback on this profile writes register 4 as `0x30`, LOUT1 and ROUT1, and leaves LOUT2 and ROUT2 off so the amplifier inputs stay quiet while GPIO21 is high for the backlight. Register 2 is released as `0x00` on this profile too ([P-0095](pitfalls.md#p-0095-dac-release)). The specification rates the speaker outputs at 3 W. The parameter table also lists a TF card up to 64 GB, a 3.7 V cell, and 5 V at up to 2 A with charging. The supply row is 4.7 V to 5.3 V, more than 1 A. Section 7.1 allows feeding the UART socket and the power socket together. The I/O table lists 12 mA as the maximum pin current. Those are ratings, not a measured rail current ([P-0020](pitfalls.md#p-0020-brownout)). The sleep current of this board is unmeasured ([D-0022](decisions.md#d-0022-power-and-enclosure), [P-0089](pitfalls.md#p-0089-sleep-current)).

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

KEY2 is absent on the product DIP. Position 1 is off, and GPIO13 is the screen CS ([D-0033](decisions.md#d-0033-audio-kit-dip)).

The JTAG header is MTDO on GPIO15, MTCK on GPIO13, MTDI on GPIO12, MTMS on GPIO14. The other headers carry GPIO21, GPIO22, GPIO19, GPIO23, GPIO18, GPIO5, and RXD0, TXD0, reset, GPIO0. The datasheet's 14-pin list is GND, IO0, reset, TX0, RX0, 3.3 V, 3.3 V, IO21, IO22, IO19, IO23, IO18, IO5, GND. The header pin named reset is the EN net. The instruction sheet names the reset button EN, and a press resets the system. KEY3 through KEY6, and the amplifier control, use the GPIO pins on that header. LED4 is GPIO22. LED5 is GPIO19. The added screen uses GPIO23, GPIO22, GPIO5, GPIO21, and GPIO13, and the reset pin for RST ([D-0026](decisions.md#d-0026-audio-kit-screen)). GPIO13 is JTAG MTCK. The product DIP is 00110 from position 1: position 4 on connects that header pin, position 2 off keeps TF DATA3 off the wire, and position 1 off keeps KEY2 off it. The TF card is SDMMC slot 1 at 1-bit width, CLK GPIO14, CMD GPIO15, DATA0 GPIO2. Leave the card out at reset ([D-0033](decisions.md#d-0033-audio-kit-dip), [P-0091](pitfalls.md#p-0091-audio-kit-dip)).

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

BL drives an NPN base through R5, 1 kΩ. On an unmodified module, R6, 10 kΩ, holds that base at VCC, so an open BL pin leaves the backlight on. R6 is removed on this module. The emitter is ground. The collector sinks four LED cathodes, each through 39 Ω. The LED current comes from VCC. High on BL turns the backlight on. PWM on BL is how this module dims. The module has no touch controller. On the kit, IO21 reaches both NS4150C CTRL pins through R46, and R51 holds that CTRL node at ground. The values of R46 and R51 are not readable on the sheet. CTRL low shuts the amplifier down. With R6 gone, that pulldown holds the backlight off and both amplifiers shut down until IO21 is driven. The image then drives GPIO21 high or low and does not pulse it ([P-0093](pitfalls.md#p-0093-audio-kit-backlight)). That is the two sheets. It does not need another probe pass.

J1 RST goes straight to the controller RESET pin. The module sheet shows no pull on that net, so an open pin floats. The panel reset is low while power comes up, then high. The kit header pin named reset is EN, which is high while the chip runs and low while the reset button holds the chip in reset. Tie the module RST pin to that header pin. The RST GPIO stays unset. A power-on or the reset button pulls EN low and resets the controller with the chip. A restart that leaves EN high does not. The init then sends software reset `0x01` and waits 120 ms ([P-0092](pitfalls.md#p-0092-kit-panel)).

The ILI9341 pin table calls CSX active low and says the pin can be permanently fixed low in MPU interface mode only. Note 1 says a CSX tied to VSS has no abnormal visible effect in Parallel interface mode, and that it does not restrict the parallel protocols. The 4-line serial table shows CSX low during a transfer. The write sequence says the serial interface is initialized while CSX is high, and a falling edge on CSX starts the transmission. CSX may return high between a byte and the next command. This module is 4-wire SPI. CS is GPIO13, the JTAG header pin MTCK. The product DIP is 00110 from position 1 ([D-0033](decisions.md#d-0033-audio-kit-dip)). GPIO14 stays the TF clock. The card, when used, is 1-bit on CLK, CMD, and DATA0. Leave the card out at reset: DATA2 is GPIO12 ([P-0091](pitfalls.md#p-0091-audio-kit-dip)). Note 1 does not allow a cable that holds CS at ground ([P-0084](pitfalls.md#p-0084-cs-tied-low)). The image still requires a CS GPIO before the panel opens. The profile assigns CS as GPIO13 ([D-0017](decisions.md#d-0017-a1s-kit)). The cable for this kit is below.

| Waveshare pin | Kit connection |
| --- | --- |
| DIN | GPIO23. This is also KEY4 |
| SCK | GPIO22. This is also LED4 |
| CS | GPIO13. JTAG header MTCK. DIP position 4 on, positions 1 and 2 off |
| DC | GPIO5. This is also KEY6 |
| BL | GPIO21. This is also NS4150C CTRL, through R46 |
| RST | Header pin named reset. That pin is EN |

### What remains on this kit

The I2C label on this kit is the second one: SDA GPIO33, SCL GPIO32, address `0x10`. The bit clock measured on this kit is GPIO27. With the ADC powered, the codec toggled GPIO25 682 times, so the word clock is GPIO25. With the ESP32 driving those clocks, the 2026-11-28 count moved GPIO35, so ASDOUT is that pin. The screen cable is recorded above, including CS on GPIO13 and RST on the header reset pin. The profile assigns that map ([D-0017](decisions.md#d-0017-a1s-kit)). The sink mode is in this image. What remains of phase 2 is a heard run of line-to-Bluetooth and Bluetooth-to-the-jack ([D-0003](decisions.md#d-0003-boards)). The kit init uses the same register sequence as the Core and sets MADCTL `0x28`. That is the Core value `0x08` with MV set, so the window is 320×240. MY and MX stay clear until a look at this glass. A red and blue swap on this glass would clear the BGR bit. That swap has not been seen ([P-0092](pitfalls.md#p-0092-kit-panel)). The key map is KEY1 Back, KEY3 Next, and KEY5 Activate ([D-0020](decisions.md#d-0020-button-map)). KEY5 is GPIO18. KEY6 is GPIO5 and is DC on this cable, and KEY4 is GPIO23 and is DIN. A press on either grounds that wire. GPIO21 low shuts both NS4150C amplifiers down and, with R6 removed, holds the backlight off.

## Atom Lite stack

Not the first hardware. The vendor page agrees with the constraints already kept from the 2026-11-01 check:

- ESP32-PICO-D4, 4 MB flash, 520 KB SRAM. The page does not list PSRAM.
- Header pins G19, G21, G22, G23, G25, G33. Grove is GND, 5 V, G26, G32. Grove red is 5 V ([P-0026](pitfalls.md#p-0026-grove-5-v)).
- Button G39, RGB LED G27, infrared G12. The vendor I2C row is SCL on G21 and SDA on G25.
- Original ESP32 master clock only from GPIO0, GPIO1, and GPIO3. None of those is on this header, so a codec that needs a master clock gets it from the middle board, and the ESP32 is the I2S slave ([P-0012](pitfalls.md#p-0012-one-clock-master)).

The Atomic Battery Base is a separate pack: 3.7 V, 200 mAh, boosted to 5 V at up to 300 mA. The switch selects boost or charge, not both. Battery sense is a 1 MΩ / 1 MΩ divider onto GPIO33. The vendor formula is cell voltage = 2 × the pin voltage at 12-bit full scale against 3.3 V. That formula is not a measured runtime ([D-0022](decisions.md#d-0022-power-and-enclosure)).

A PCM1808 can sample a jack. It cannot play one ([P-0023](pitfalls.md#p-0023-adc-only), [D-0018](decisions.md#d-0018-atom-codec)).

## Shared

Classic Bluetooth exists on the original ESP32 and not on the S3 or the C and H series ([P-0003](pitfalls.md#p-0003-classic-bluetooth)). The 2017 Core sheet has no PSRAM, and the 2018.03 bench PCB is still on the 4 MB side of the 2020.6 change. The Audio Kit datasheet V1.1 states 4 MB flash and 64 Mbit PSRAM. The 2026-11-27 boot on this kit reported chip revision v3.1, flash ID `generic`, and 8192k. The Audio Kit image header is 8 MB. The Core Basic boot on the other board reported a GD part and 4096k, and that image header is 4 MB. The Atom Lite page lists 4 MB flash and no PSRAM. During an SBC stream on the Core Basic, diagnostics read a free heap moving through the 140000s, a minimum of 140116, and a largest block of 110592. The 2026-11-28 `aac-heap` open beside that encoder returned ok, and after close the largest block read 110592 again, with the minimum at 81352 for the rest of that boot ([P-0004](pitfalls.md#p-0004-sbc-first), [D-0031](decisions.md#d-0031-aac-heap-probe), [roadmap](roadmap.md)). The source registers AAC and SBC. One stream opens one encoder ([P-0086](pitfalls.md#p-0086-aac-source)). Each board fragment under `boards/` names the flash size. The shared `sdkconfig.defaults` does not. The IDF default of 2 MB is not a measurement.

## Documents

Stored under `docs/3rd-party/`. Not in git.

| File | What it is |
| --- | --- |
| `ai-thinker/ESP32-A1S_Specification_V2.3.pdf` | Module specification, 2021-06-09 |
| `ai-thinker/ESP32-Audio-Kit_V2.2_datasheet.pdf` | Kit specification V1.1, 2021-06-30 |
| `ai-thinker/ESP32-Audio-Kit_v2.2_schematic.pdf` | Kit schematic, 2019-04-09, the board on the bench |
| `ai-thinker/ESP32-Audio-Kit_instruction.pdf` | English start sheet for the kit |
| `everest/ES8388.pdf` | ES8388 datasheet, revision 5, July 2018 |
| `nsiway/NS4150C.pdf` | NS4150C speaker amplifier. CTRL low shuts the part down. Identified on this kit |
| `m5stack/M5-Core-Schematic_20171206.pdf` | Core schematic, 2017-12-06 |
| `m5stack/M144_Module_Audio_schematic_v10.pdf` | Module Audio schematic |
| `m5stack/M144_I2C_protocol.pdf` | STM32 register sheet, 2026-08-11 |
| `m5stack/A014_M5GO_Bottom_schematic.pdf` | M5GO Bottom schematic |
| `m5stack/Sch_BOTTOM_v1.1.pdf` | Base Bottom v1.1 schematic, SKU C001-C2. Read 2026-11-28, not fitted |
| `m5stack/SCH_Base_Dual_16340_v0.2.pdf` | Base Dual 16340 schematic, SKU A179, 2025-11-17. Read 2026-11-28, not fitted |
| `m5stack/ILI9342C.pdf` | Panel controller named for the later Basic |
| `m5stack/IP5306_REG_V1.4.pdf` | IP5306 register note |
| `waveshare/2.4inch_LCD_Module_Sch.pdf` | Waveshare 2.4inch LCD Module schematic |
| `waveshare/ILI9341_DS.pdf` | ILI9341 datasheet, V1.05, 2010-12-27 |

The pages those files came from:

- [Basic, SKU K001](https://docs.m5stack.com/en/core/Basic)
- [M5GO Bottom, SKU A014](https://docs.m5stack.com/en/base/Base_M5GO_Bottom)
- [Base Bottom v1.1, SKU C001-C2](https://docs.m5stack.com/en/base/Base_Bottom_v1.1)
- [Base Dual 16340, SKU A179](https://docs.m5stack.com/en/base/Base_Dual_16340)
- [Module Audio, SKU M144](https://docs.m5stack.com/en/module/Module_Audio)
- [Atom Lite, SKU C008](https://docs.m5stack.com/en/core/Atom-Lite)
- [Atomic Battery Base, SKU A151](https://docs.m5stack.com/en/atom/Atomic_Battery_Base)
- [Waveshare 2.4inch LCD Module](https://www.waveshare.com/wiki/2.4inch_LCD_Module)
