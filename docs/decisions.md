# Decisions

Status: baseline · 2026-11-25

Ids are stable. A new decision takes the next number. Status is Decided or Undecided. A recommendation is not a decision.

| Id | Status | Summary |
| --- | --- | --- |
| [D-0001](#d-0001-name) | Decided | The product is named Portula |
| [D-0002](#d-0002-jobs) | Decided | Four bridges, renderer before the line sender, and no Spotify |
| [D-0003](#d-0003-boards) | Decided | Core Basic through phase 2. The Audio Kit test closes phase 2 |
| [D-0004](#d-0004-one-image) | Decided | One image, one board profile, one radio mode |
| [D-0005](#d-0005-framework) | Decided | C on ESP-IDF v6.1 through this nixpkgs pin |
| [D-0006](#d-0006-pcm) | Decided | 16-bit stereo, 44.1 or 48 kHz, SBC first |
| [D-0007](#d-0007-ui) | Decided | Three actions, buttons and a screen, no touch yet |
| [D-0008](#d-0008-seam) | Decided | Commands and one snapshot between UI and bridge |
| [D-0009](#d-0009-phases) | Decided | The phase split in the roadmap |
| [D-0010](#d-0010-license) | Decided | Apache License 2.0 |
| [D-0011](#d-0011-devcontainer) | Decided | Optional Ubuntu 26.04 session, three host profiles |
| [D-0012](#d-0012-python) | Decided | No project Python in the flake |
| [D-0013](#d-0013-cursor-files) | Decided | Spec stays `docs/`. Tracking replaced by [D-0028](#d-0028-ide-files) |
| [D-0014](#d-0014-jacks) | Decided | Confirm each jack before selecting a codec mux |
| [D-0015](#d-0015-gitignore) | Decided | Scratch, vendor copies, build output, and `.env` stay untracked |
| [D-0016](#d-0016-core-basic-map) | Decided | 2018.03 Core: M144 side A, one cell in the GO Bottom |
| [D-0017](#d-0017-a1s-kit) | Undecided | Audio Kit ASDOUT is GPIO35. CS is GPIO13. The audio run stays open |
| [D-0018](#d-0018-atom-codec) | Undecided | Atom Lite codec, which must include a DAC |
| [D-0019](#d-0019-network-sender) | Undecided | AirPlay and DLNA roles for the line sender |
| [D-0020](#d-0020-button-map) | Decided | KEY1 Back, KEY3 Next, KEY5 Activate |
| [D-0021](#d-0021-palette) | Decided | The UI palette and one accent per mode |
| [D-0022](#d-0022-power-and-enclosure) | Undecided | Measured rail and sleep current, case, approvals |
| [D-0023](#d-0023-remote) | Undecided | Git remote |
| [D-0024](#d-0024-branch-and-commit-names) | Decided | Topic branches and commit subjects |
| [D-0025](#d-0025-network-renderer) | Undecided | AirPlay and DLNA roles for the renderer |
| [D-0026](#d-0026-audio-kit-screen) | Decided | Waveshare 2.4inch LCD on the Audio Kit |
| [D-0027](#d-0027-github-checks) | Decided | GitHub runs the host suite, then builds the image |
| [D-0028](#d-0028-ide-files) | Decided | `.cursor/` and `.vscode/` stay local |
| [D-0029](#d-0029-a1s-pin-probe) | Decided | Audio Kit pin probe is a default-off pass of this image |
| [D-0030](#d-0030-core-pack) | Undecided | Which pack replaces the M5GO Bottom |
| [D-0031](#d-0031-aac-heap-probe) | Decided | AAC heap probe is a default-off pass of this image |
| [D-0032](#d-0032-standby) | Undecided | Whether Settings has a low-power row |
| [D-0033](#d-0033-audio-kit-dip) | Decided | Audio Kit DIP 00110, CS on MTCK, TF card at 1 bit |

## Decided

### D-0001 Name

- **Status:** Decided
- **Choice:** The product and the repository are named Portula.
- **Source:** Project decision, 2026-11-01, restated when this tree started on 2026-11-23. Porta is the gate. A postern is the small side gate. Portula is the diminutive.
- **Consequence:** The Kconfig menu, the log tag, and these docs use that name.

### D-0002 Jobs

- **Status:** Decided
- **Choice:** Four jobs, in this order. Line in to Bluetooth A2DP. A2DP to the 3.5 mm jack. An AirPlay or DLNA stream played on the 3.5 mm jack. Line in to an AirPlay or DLNA listener. Spotify is not a job.
- **Source:** Project decision, 2026-11-23. The first writing had three jobs and sent the jack outward. The same day the renderer moved ahead of the sender. An ESP32 can advertise and play a stream it receives. Sending live audio to a current AirPlay or DLNA listener means speaking that listener's protocol as a client. Porta stalled after login because the access point refuses the legacy audio key. Postern stalled with it.
- **Consequence:** [P-0001](pitfalls.md#p-0001-spotify-stays-halted). Phase 3 is the renderer. Phase 4 is the sender. Each protocol stays open ([D-0025](#d-0025-network-renderer), [D-0019](#d-0019-network-sender)). [P-0050](pitfalls.md#p-0050-renderer-before-sender).

### D-0003 Boards

- **Status:** Decided
- **Choice:** Bring up the M5 Core Basic (2018.3) with Module Audio and the M5 GO Bottom, and the ESP32-Audio-Kit V2.2 with the Waveshare 2.4inch LCD Module, before the M5 Atom Lite stack.
- **Source:** Project decision, 2026-11-23. The Atom Lite middle board is still unbuilt. On 2026-11-24 the audio module was named M144 and the kit was named the ESP32-Audio-Kit V2.2. The same day the kit moved to the end of phase 2. On 2026-11-25 the screen was named ([D-0026](#d-0026-audio-kit-screen)). The kit GPIO assignment stays open until that test.
- **Consequence:** Phase 1 and phase 2 land on the Core Basic. The last step of phase 2 is the Audio Kit pin-map test and a run of line-to-Bluetooth and Bluetooth-to-the-jack on that board ([roadmap](roadmap.md), [D-0017](#d-0017-a1s-kit)). The Atom Lite profile exists so the image has one place to name it, and no driver is written for it until the board exists.

### D-0004 One image

- **Status:** Decided
- **Choice:** This repository is one ESP-IDF application. The board is a Kconfig profile. One mode owns the radio at a time. There is no second board for Bluetooth.
- **Source:** Project decision, 2026-11-23. Porta's radio split existed because Wi-Fi and A2DP had to run together. These jobs are alternatives. Postern's one-image rule is the other half.
- **Consequence:** Do not add `firmware/`, an example image, or a Stamp Pico tree ([P-0044](pitfalls.md#p-0044-one-image)). Do not start Wi-Fi and Classic Bluetooth together ([P-0002](pitfalls.md#p-0002-one-radio)).

### D-0005 Framework

- **Status:** Decided
- **Choice:** C on ESP-IDF v6.1, target `esp32`. `idf.py` comes from [hnaderi/espidf-nix](https://github.com/hnaderi/espidf-nix) followed to nixpkgs `nixos-26.05`. The entry is `nix develop`.
- **Source:** Project decision, 2026-11-23. A2DP on this chip was already carried by Postern's shell. Porta's Rust and cspot path was the Spotify player, which this product does not have.
- **Consequence:** Arduino, M5Unified as the application, PlatformIO, esp-hal, and a second IDF version stay out ([P-0032](pitfalls.md#p-0032-idf-flake)). ESP-ADF and an Arduino panel library stay out ([P-0056](pitfalls.md#p-0056-second-framework)). The nixpkgs `esptool` package stays out ([P-0047](pitfalls.md#p-0047-esptool)).

### D-0006 PCM

- **Status:** Decided
- **Choice:** 16-bit stereo at 44.1 kHz or 48 kHz. This chip does not resample. SBC is the A2DP codec that must work. The source registers MPEG-4 AAC LC at 44.1 kHz, then the same codec at 48 kHz, then SBC. The stream is AAC when the sink accepts one of those rates. Otherwise the stream is SBC. One session opens one encoder.
- **Source:** The Postern codec contract, kept on 2026-11-23 because the RAM limit on an ESP32 without PSRAM is unchanged. On 2026-11-28 the `aac-heap` pass opened the encoder beside the SBC encoder and closed it again ([roadmap](roadmap.md)). The same day the source was asked to prefer AAC, with SBC as the fallback.
- **Consequence:** [P-0004](pitfalls.md#p-0004-sbc-first), [P-0005](pitfalls.md#p-0005-no-resample).

### D-0007 UI

- **Status:** Decided
- **Choice:** Back, Next, and Activate are the only navigation actions. The left key is Back. The middle key is Next, and the list wraps. The right key is Activate: open, OK, and confirm. The marks are a triangle pointing left, a triangle pointing down, and a circle. The first boards use buttons and a screen. They do not use touch. The Atom Lite maps those actions later.
- **Source:** Project decision, 2026-11-23. Porta kept one action set across the wheel, the buttons, and the touchscreen. The first Portula boards have no wheel and no touch. Revised 2026-11-28 so the three keys are these three actions. Previous is not a key.
- **Consequence:** [P-0016](pitfalls.md#p-0016-one-navigation-model). The Core Basic binding is [ui design](ui-design.md#actions). The Audio Kit keys stay [D-0020](#d-0020-button-map).

### D-0008 Seam

- **Status:** Decided
- **Choice:** The screen sends commands. The bridge publishes one snapshot: mode, link, a short label, and the small home-screen status (level step, meter bins, clip, jack presence when known, battery step). PCM stays in the bridge.
- **Source:** Porta's panel/player seam, kept on 2026-11-23 without the player. Extended on 2026-11-24 so the home screen can show level and clip without samples crossing the seam.
- **Consequence:** [P-0017](pitfalls.md#p-0017-ui-seam). The field list is [software](software.md) and [ui design](ui-design.md).

### D-0009 Phases

- **Status:** Decided
- **Choice:** Phase 1 is line to Bluetooth and the UI that can pair. Phase 2 is Bluetooth to the jack. Phase 3 is the network renderer on the jack. Phase 4 is line to the network. The Atom Lite stack is not a phase.
- **Source:** Project decision, 2026-11-23, revised the same day so the renderer precedes the sender.
- **Consequence:** [roadmap](roadmap.md), [P-0015](pitfalls.md#p-0015-phase-creep), [P-0050](pitfalls.md#p-0050-renderer-before-sender).

### D-0010 License

- **Status:** Decided
- **Choice:** Apache License 2.0, the same license as Porta and Postern.
- **Source:** Project decision, 2026-11-23.
- **Consequence:** `LICENSE` at the repository root.

### D-0011 Devcontainer

- **Status:** Decided
- **Choice:** The container is optional. Ubuntu 26.04 is the session. Three profiles: NixOS host, Nix host, and Other host. NixOS and Nix bind the host store. Other installs pinned Nix 2.35.4 into the volume `portula-devcontainer-nix`.
- **Source:** Postern's profile split, 2026-11-01, with Porta's pin on the installer. Restated for this tree on 2026-11-23.
- **Consequence:** [operations](operations.md). [P-0034](pitfalls.md#p-0034-ubuntu-uid) through [P-0041](pitfalls.md#p-0041-fhs-namespace).

### D-0012 Python

- **Status:** Decided
- **Choice:** The flake does not carry `python3`, `uv`, or `pip`. The hook is standard-library Python started by the host `python3`. `idf.py` keeps its own Python under `~/.espressif`. A later `.venv` is created with `uv` on the day a script imports a third-party package.
- **Source:** The shared Porta and Postern policy, kept on 2026-11-23.
- **Consequence:** [P-0027](pitfalls.md#p-0027-pip).

### D-0013 Cursor files

- **Status:** Decided
- **Choice:** Decisions, pitfalls, and operational steps live in `docs/`. A rule only points at them. On 2026-11-23 the rules and the hook were part of this tree. [D-0028](#d-0028-ide-files) replaced that tracking choice.
- **Source:** Project decision, 2026-11-23. Porta gitignored `.cursor/` because a bootstrap skill held the hook. This tree has no such skill, and the hook was requested in the skeleton.
- **Consequence:** [P-0030](pitfalls.md#p-0030-cursor-text).

### D-0014 Jacks

- **Status:** Decided
- **Choice:** Each board's input jack and output jack are confirmed before firmware selects a codec mux. On Module Audio the TRS jack is microphone only and the TRRS jack is headphone output plus microphone. On the Audio Kit V2.2 schematic, J1 is the line input and J2 is the headphone output. Neither reading is a copied GPIO map.
- **Source:** Porta Module Audio, restated on 2026-11-23. The M144 sheet was read on 2026-11-24. The Audio Kit V2.2 schematic was read the same day.
- **Consequence:** [P-0010](pitfalls.md#p-0010-jacks). Module Audio's TRS and TRRS roles are now read. The Audio Kit's two jack functions are named and not yet matched to shells ([hardware](hardware.md)).

### D-0015 Gitignore

- **Status:** Decided
- **Choice:** `tmp/`, `docs/3rd-party/`, the ESP-IDF build directory, `sdkconfig`, `managed_components`, `.venv`, `.env`, `.cursor/`, and `.vscode/` are untracked. `tmp/design-notes/` remains scratch and decides nothing. Vendor datasheets and schematics go in `docs/3rd-party/`. The facts a profile needs are written into `docs/` in the same change.
- **Source:** The Porta and Postern ignore rules, kept on 2026-11-23. `docs/3rd-party/` was added on 2026-11-24 for the board documents. There is no `.env` yet and no `env.example`. `.cursor/` and `.vscode/` were added on 2026-11-25 ([D-0028](#d-0028-ide-files)).
- **Consequence:** Do not store a specification only under `tmp/` or only under `docs/3rd-party/`.

### D-0024 Branch and commit names

- **Status:** Decided
- **Choice:** A topic branch is `category/short-topic`. The default branch is `main` and has no prefix. A commit subject is `type: summary`. Categories and types are listed in [operations](operations.md#git).
- **Source:** Project decision, 2026-11-23. The form comes from the earlier trees. Their categories, release-train names, and product names were not kept.
- **Consequence:** The Git section of [operations](operations.md#git).

### D-0016 Core Basic map

- **Status:** Decided
- **Choice:** On the 2018.03 Core the only cell is the one in the M5GO Bottom. The Core's own cell was removed. The M144 switch has one position and it is set to side A. That connects DIN, DOUT, LRCK, SCLK, and MCLK to GPIO34, GPIO15, GPIO12, GPIO13, and GPIO0.
- **Source:** Bench reading, 2026-11-24. The PCB mark, the USB-C trial, and the TN panel are recorded in [hardware](hardware.md).
- **Consequence:** Those five GPIOs are the I2S map for this profile. GPIO13, GPIO15, and GPIO34 are still tied to the bottom board ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). Do not put the Core cell back in beside the bottom cell ([P-0021](pitfalls.md#p-0021-parallel-cells)). A pack that leaves those pins open is [D-0030](#d-0030-core-pack). This choice still names the GO cell until that closes. The face-button actions are [ui design](ui-design.md#actions). The Audio Kit keys stay [D-0020](#d-0020-button-map).

### D-0020 Button map

- **Status:** Decided
- **Choice:** On the ESP32-Audio-Kit V2.2, KEY1 is Back, KEY3 is Next, and KEY5 is Activate. KEY1 is GPIO36, KEY3 is GPIO19, and KEY5 is GPIO18. KEY2, KEY4, and KEY6 are not actions. KEY4 is GPIO23 and KEY6 is GPIO5.
- **Source:** The working map matched the Core Basic face. The 2026-11-27 pass read each of KEY1 through KEY6 as active low. The codec answered on GPIO33 and GPIO32, and the bit clock on this kit is GPIO27, so KEY5 on GPIO18 stays a key ([hardware](hardware.md)). Closed 2026-11-27. Revised 2026-11-28 with the Core face: the left key is Back, the middle key is Next, and the right key is Activate.
- **Consequence:** [ui design](ui-design.md#actions). The kit profile symbols stay unset until [D-0017](#d-0017-a1s-kit) assigns that profile. KEY6 is DC and KEY4 is DIN on the screen cable, so a press on either grounds that wire. On the product DIP, position 1 is off, so KEY2 is absent and GPIO13 is the screen CS ([D-0033](#d-0033-audio-kit-dip)).

### D-0021 Palette

- **Status:** Decided
- **Choice:** The colors in [ui design](ui-design.md#palette). Each mode has one accent. Warning is separate.
- **Source:** Chosen 2026-11-24 with the Core Basic layout. The scratch note's mode numbers were not kept. The accents follow [D-0009](#d-0009-phases). The 2018.03 panel is TN, so the hex values are the specified colors ([P-0054](pitfalls.md#p-0054-core-basic-panel)).
- **Consequence:** [ui design](ui-design.md) is the palette. A later screen uses these tokens.

### D-0026 Audio Kit screen

- **Status:** Decided
- **Choice:** The ESP32-Audio-Kit V2.2 screen is the Waveshare 2.4inch LCD Module. The controller is the ILI9341. The link is 4-wire SPI, the glass is 240×320, and the module is powered from 3.3 V.
- **Source:** Chosen 2026-11-25. The module schematic and the ILI9341 datasheet are under `docs/3rd-party/waveshare/`. The wiki's Raspberry Pi and Arduino tables are not this board's pins. Revised 2026-11-30 to put CS on MTMS, then revised 2026-12-01: CS is the JTAG header pin MTCK ([D-0033](#d-0033-audio-kit-dip)). CS is not held at ground ([P-0084](pitfalls.md#p-0084-cs-tied-low)).
- **Consequence:** The UI grid stays 320×240 by rotation ([ui design](ui-design.md)). This module has no touch path. The cable for this kit is in [hardware](hardware.md). CS is GPIO13, the JTAG header pin MTCK ([D-0033](#d-0033-audio-kit-dip)). RST is the header pin named reset, which is the EN net. The profile symbols stay with [D-0017](#d-0017-a1s-kit). A 5 V supply on this module raises the logic pins to 5 V ([P-0057](pitfalls.md#p-0057-waveshare-logic-level)).

### D-0027 GitHub checks

- **Status:** Decided
- **Choice:** The check is GitHub Actions on hosted Ubuntu. The runner installs Nix, enters `nix develop`, and runs `test/run`. That command runs the host suite, then `idf.py build` for target `esp32`. A green check is not a listening test. Vulnerability reports use GitHub private reporting. Contributions are under Apache 2.0. The remote stays open ([D-0023](#d-0023-remote)).
- **Source:** Project request, 2026-11-25, before the first push.
- **Consequence:** [operations](operations.md), `CONTRIBUTING.md`, `SECURITY.md`, `test/run`, `.github/workflows/test.yml`. [P-0058](pitfalls.md#p-0058-runner-namespace), [P-0059](pitfalls.md#p-0059-host-suite).

### D-0028 IDE files

- **Status:** Decided
- **Choice:** `.cursor/` and `.vscode/` stay on the machine that uses them. They are gitignored. A clone does not contain the rules, the hook, or the editor profile. Decisions, pitfalls, and operational steps stay in `docs/`.
- **Source:** Project request, 2026-11-25, before the first push. This replaces the tracking choice in [D-0013](#d-0013-cursor-files).
- **Consequence:** `.gitignore`. [operations](operations.md). [P-0030](pitfalls.md#p-0030-cursor-text).

### D-0029 A1S pin probe

- **Status:** Decided
- **Choice:** The Figure 7 measurement is `probe/` in this image. `CONFIG_PORTULA_A1S_PIN_PROBE` stays off in `sdkconfig.defaults`. The bench build appends `probe/sdkconfig.defaults` and writes its `sdkconfig` under `build/a1s-pin-probe/`. That file sets an 8 MB image header for this kit. `test/run` does not build that pass. The pass scans both I2C labels, programs the ES8388, lets the codec drive the bit clock while the ESP32 drives only MCLK on GPIO0, clears ADC power-down before counting GPIO25, powers the DACs with their outputs left off only if GPIO25 is still, then drives BCLK on GPIO27 and LRCK on GPIO25. Register 43 is written while register 2 is still held. After those clocks the level writes are tried again, and register 2 is released only when register 3 and register 14 read back. It counts edges on GPIO35 for LINPUT1/RINPUT1 and again for LINPUT2/RINPUT2 on that same clock. It does not clock GPIO5. It then reads the six keys and the headphone-jack switch. It does not drive DSDIN, ShutDown, the LEDs, or the Waveshare wires. GPIO0 is released after each clock trial.
- **Source:** Project request, 2026-11-27. The module specification photographs one schematic twice, and the kit page does not say which label is on the board. The procedure has to be in the tree other people clone. On 2026-11-28 the ASDOUT count gained the same register 43 write and register 2 release the Core image uses. The 2026-11-27 count left the serial port in reset ([hardware](hardware.md)).
- **Consequence:** [operations](operations.md), [hardware](hardware.md), [software](software.md). The 2026-11-27 `result:` line and the 2026-11-28 `asdout result:` line are recorded in [hardware](hardware.md). The Audio Kit GPIO symbols stay unset. Naming GPIO35 does not close [D-0017](#d-0017-a1s-kit). There is no second application ([P-0044](pitfalls.md#p-0044-one-image), [P-0062](pitfalls.md#p-0062-a1s-pin-probe)).

### D-0031 AAC heap probe

- **Status:** Decided
- **Choice:** The AAC open on the Core Basic is `probe/` in this image. `CONFIG_PORTULA_AAC_HEAP_PROBE` stays off in `sdkconfig.defaults`. The bench build appends `probe/sdkconfig.aac-heap` and writes its `sdkconfig` under `build/aac-heap-probe/`. That file turns on `AUDIO_ENCODER_AAC_SUPPORT` and does not set a flash size. `test/run` does not build that pass. On the first SBC stream the encoder task opens one AAC encoder at 44.1 kHz, stereo, 16-bit, 128 kbit/s, raw, logs the free heap, the minimum free heap, and the largest block, encodes one silent frame, and closes the encoder. The product source registers AAC and SBC ([P-0086](pitfalls.md#p-0086-aac-source)).
- **Source:** Project request, 2026-11-28. During an SBC stream the diagnostics read a free heap moving through the 140000s, a minimum of 140116, and a largest block of 110592. The same day the pass logged the open beside that encoder ([roadmap](roadmap.md)).
- **Consequence:** [operations](operations.md), [software](software.md), [roadmap](roadmap.md). The pass does not register an AAC endpoint, and a log is not a passed session ([P-0004](pitfalls.md#p-0004-sbc-first), [P-0006](pitfalls.md#p-0006-external-codec), [P-0069](pitfalls.md#p-0069-discover-window), [P-0085](pitfalls.md#p-0085-aac-heap-probe)).

### D-0033 Audio Kit DIP

- **Status:** Decided
- **Choice:** On the ESP32-Audio-Kit V2.2 the DIP reads 00110 from position 1 through position 5. 0 is off and 1 is on. Position 1 off leaves KEY2 off GPIO13. Position 2 off leaves TF DATA3 off GPIO13. Position 3 on connects GPIO15 to TF CMD. Position 4 on connects GPIO13 to JTAG MTCK. Position 5 off leaves GPIO15 off JTAG MTDO. The Waveshare CS wire is that MTCK pin, GPIO13. A TF card on this board uses SDMMC slot 1 at 1-bit width: CLK GPIO14, CMD GPIO15, DATA0 GPIO2. DATA3 stays off the ESP32. The card is out of the socket at reset.
- **Source:** Project decision, 2026-12-01. The 2026-11-30 cable put CS on MTMS, GPIO14, which is the card clock ([P-0090](pitfalls.md#p-0090-screen-cs-on-mtms)). DATA3 is not a 1-bit data line. The card holds DATA3 high from its own pull-up, so it stays in SD mode. IDF v6.1 drives DATA3 only for a 4-bit slot. GPIO12 is DATA2, the DIP does not lift it, and GPIO12 high at reset selects 1.8 V flash ([P-0091](pitfalls.md#p-0091-audio-kit-dip)).
- **Consequence:** [hardware](hardware.md). [D-0026](#d-0026-audio-kit-screen). [D-0017](#d-0017-a1s-kit) stays open. This choice does not assign the Audio Kit profile and does not add card playback or card recording to the image. KEY2 is absent ([D-0020](#d-0020-button-map)).

## Undecided

### D-0017 A1S kit

- **Status:** Undecided
- **Question:** The 2026-11-27 bench pass answered the second Figure 7 label: SDA GPIO33, SCL GPIO32, address `0x10`, bit clock GPIO27, word clock GPIO25. This kit's ESP32 is chip revision v3.1, and its flash reading is 8192k. The probe header is 8 MB. The 2026-11-28 count, after register 2 read `0x55` and register 43 read `0x80`, printed `asdout result: GPIO35 is toggling.` ASDOUT is GPIO35. The Waveshare cable is GPIO21 BL, GPIO22 SCK, GPIO23 DIN, GPIO5 DC, GPIO13 CS, and RST tied to the header pin named reset, which is the EN net. GPIO13 is the JTAG header pin MTCK. The DIP is 00110 from position 1. The TF card is 1-bit, and it is out of the socket at reset ([D-0033](#d-0033-audio-kit-dip)). R6 on the module is removed. The module no longer holds the BL base at VCC, and the kit pulldown holds that net low. ILI9341 note 1 settles CS tied to VSS for the parallel interface. This module is 4-wire SPI ([hardware](hardware.md), [D-0026](#d-0026-audio-kit-screen), [P-0084](pitfalls.md#p-0084-cs-tied-low), [P-0091](pitfalls.md#p-0091-audio-kit-dip)).
- **Blocks:** The Audio Kit profile until the end of phase 2. What remains is assigning the profile, including CS on GPIO13, and a run of line-to-Bluetooth and Bluetooth-to-the-jack on this board ([D-0003](#d-0003-boards), [D-0029](#d-0029-a1s-pin-probe)). The button map is [D-0020](#d-0020-button-map). The codec bus is GPIO33 and GPIO32 ([P-0055](pitfalls.md#p-0055-audio-kit-codec-pins)).

### D-0018 Atom codec

- **Status:** Undecided
- **Question:** Which codec board. It has to sample a jack and play a jack. A PCM1808 does only the first.
- **Blocks:** Any Atom Lite image beyond the profile name. The scratch fit check does not close this.

### D-0019 Network sender

- **Status:** Undecided
- **Question:** Whether phase 4 is AirPlay, DLNA, or both, and which codecs the sender offers.
- **Blocks:** Phase 4. Porta's receiver list (AirPlay 1, LPCM, WAV PCM, ALAC) was for a player, not for this sender. The Core Basic has no PSRAM. The sender has to fit beside Wi-Fi after Bluetooth has stopped. A short PCM or DLNA push stays among the options. AirPlay 2 does not ([P-0050](pitfalls.md#p-0050-renderer-before-sender)).

### D-0022 Power and enclosure

- **Status:** Undecided
- **Question:** The measured rail current, the one pack on each stack, the case, and whether any approval is in scope. The rail current includes the draw from the cell, or from the 5 V inlet, while the board is in the low-power state left open by [D-0032](#d-0032-standby). The Core pack is [D-0030](#d-0030-core-pack). The codec power-down row is not this measurement ([P-0089](pitfalls.md#p-0089-sleep-current)).
- **Blocks:** A closed case, and a standby row that quotes a runtime. It does not block a bench image ([P-0020](pitfalls.md#p-0020-brownout)).

### D-0023 Remote

- **Status:** Undecided
- **Question:** Whether this tree has a git remote, and where.
- **Blocks:** Nothing in the skeleton. Do not invent a URL.

### D-0025 Network renderer

- **Status:** Undecided
- **Question:** Whether phase 3 is an AirPlay receiver, a DLNA renderer, or both, and which encodings the first session accepts.
- **Blocks:** Phase 3. AirPlay 2 is not the assumption ([P-0050](pitfalls.md#p-0050-renderer-before-sender)). A DLNA renderer plays a stream a control point names. The first session stays 16-bit stereo PCM at 44.1 kHz or 48 kHz. FLAC and ALAC are not assumed ([D-0006](#d-0006-pcm)).

### D-0030 Core pack

- **Status:** Undecided
- **Question:** Which one pack replaces the M5GO Bottom (A014) on the 2018.03 Core. A014 loads GPIO13, GPIO15, and GPIO34. With that bottom fitted, the Soundwear played a continuous noise, and the noise stopped after the bottom was removed. The two sheets read on 2026-11-28 leave those pins untied to a part: Base Bottom v1.1 (SKU C001-C2, 110 mAh on the page) and Base Dual 16340 (SKU A179, two 700 mAh cells on the page). Both cells land on bus pin 30 ([hardware](hardware.md)).
- **Blocks:** Taking A014 out of the named stack, and deleting the load warning. It does not block the bench image on USB ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom), [P-0083](pitfalls.md#p-0083-replacement-pack), [D-0022](#d-0022-power-and-enclosure)).

### D-0032 Standby

- **Status:** Undecided
- **Question:** Whether Settings gains a row that puts the running board into a low-power state, and what that state is. The working name is standby. The label is part of the question. The row would use Activate, inside the same three actions ([D-0007](#d-0007-ui), [P-0016](pitfalls.md#p-0016-one-navigation-model)). It is not a phase 1 entry. On the Audio Kit the rails stay up while a cell is connected, so this row is not the same as opening the cell ([hardware](hardware.md)). On the Core the red control is the IP5306 key. Deep sleep wakes from an RTC GPIO. KEY1 is GPIO36. KEY3 is GPIO19 and KEY5 is GPIO18, and those two are not RTC GPIOs. The current drawn in that state is [D-0022](#d-0022-power-and-enclosure). The datasheet rows are not that current ([P-0089](pitfalls.md#p-0089-sleep-current)).
- **Blocks:** A standby control and any sleep entry in the image. It does not block phase 1 ([P-0015](pitfalls.md#p-0015-phase-creep)).
