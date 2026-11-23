# Decisions

Status: baseline · 2026-11-23

Ids are stable. A new decision takes the next number. Status is Decided or Undecided. A recommendation is not a decision.

| Id | Status | Summary |
| --- | --- | --- |
| [D-0001](#d-0001-name) | Decided | The product is named Portula |
| [D-0002](#d-0002-jobs) | Decided | Four bridges, renderer before the line sender, and no Spotify |
| [D-0003](#d-0003-boards) | Decided | Core Basic and the A1S kit before the Atom Lite stack |
| [D-0004](#d-0004-one-image) | Decided | One image, one board profile, one radio mode |
| [D-0005](#d-0005-framework) | Decided | C on ESP-IDF v6.1 through this nixpkgs pin |
| [D-0006](#d-0006-pcm) | Decided | 16-bit stereo, 44.1 or 48 kHz, SBC first |
| [D-0007](#d-0007-ui) | Decided | Four actions, buttons and a screen, no touch yet |
| [D-0008](#d-0008-seam) | Decided | Commands and one snapshot between UI and bridge |
| [D-0009](#d-0009-phases) | Decided | The phase split in the roadmap |
| [D-0010](#d-0010-license) | Decided | Apache License 2.0 |
| [D-0011](#d-0011-devcontainer) | Decided | Optional Ubuntu 26.04 session, three host profiles |
| [D-0012](#d-0012-python) | Decided | No project Python in the flake |
| [D-0013](#d-0013-cursor-files) | Decided | Rules and the hook are tracked; the spec is `docs/` |
| [D-0014](#d-0014-jacks) | Decided | Confirm each jack before selecting a codec mux |
| [D-0015](#d-0015-gitignore) | Decided | Scratch, build output, and `.env` stay untracked |
| [D-0016](#d-0016-core-basic-map) | Undecided | Core Basic electrical map |
| [D-0017](#d-0017-a1s-kit) | Undecided | A1S kit identity, pins, and the screen |
| [D-0018](#d-0018-atom-codec) | Undecided | Atom Lite codec, which must include a DAC |
| [D-0019](#d-0019-network-sender) | Undecided | AirPlay and DLNA roles for the line sender |
| [D-0020](#d-0020-button-map) | Undecided | Which key emits which action |
| [D-0021](#d-0021-palette) | Undecided | Colors |
| [D-0022](#d-0022-power-and-enclosure) | Undecided | Measured power, case, approvals |
| [D-0023](#d-0023-remote) | Undecided | Git remote |
| [D-0024](#d-0024-branch-and-commit-names) | Decided | Topic branches and commit subjects |
| [D-0025](#d-0025-network-renderer) | Undecided | AirPlay and DLNA roles for the renderer |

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
- **Choice:** Bring up the M5 Core Basic (2018.3) with M5 Audio and the M5 GO Bottom, and the ESP32-A1S kit with a small I2C or SPI screen, before the M5 Atom Lite stack.
- **Source:** Project decision, 2026-11-23. The Atom Lite middle board is still unbuilt.
- **Consequence:** Phase 1 and phase 2 target the first two. The Atom Lite profile exists so the image has one place to name it, and no driver is written for it until the board exists.

### D-0004 One image

- **Status:** Decided
- **Choice:** This repository is one ESP-IDF application. The board is a Kconfig profile. One mode owns the radio at a time. There is no second board for Bluetooth.
- **Source:** Project decision, 2026-11-23. Porta's radio split existed because Wi-Fi and A2DP had to run together. These jobs are alternatives. Postern's one-image rule is the other half.
- **Consequence:** Do not add `firmware/`, an example image, or a Stamp Pico tree ([P-0044](pitfalls.md#p-0044-one-image)). Do not start Wi-Fi and Classic Bluetooth together ([P-0002](pitfalls.md#p-0002-one-radio)).

### D-0005 Framework

- **Status:** Decided
- **Choice:** C on ESP-IDF v6.1, target `esp32`. `idf.py` comes from [hnaderi/espidf-nix](https://github.com/hnaderi/espidf-nix) followed to nixpkgs `nixos-26.05`. The entry is `nix develop`.
- **Source:** Project decision, 2026-11-23. A2DP on this chip was already carried by Postern's shell. Porta's Rust and cspot path was the Spotify player, which this product does not have.
- **Consequence:** Arduino, M5Unified as the application, PlatformIO, esp-hal, and a second IDF version stay out ([P-0032](pitfalls.md#p-0032-idf-flake)). The nixpkgs `esptool` package stays out ([P-0047](pitfalls.md#p-0047-esptool)).

### D-0006 PCM

- **Status:** Decided
- **Choice:** 16-bit stereo at 44.1 kHz or 48 kHz. This chip does not resample. SBC is the A2DP codec that must work. AAC waits until SBC has passed on that board and the free heap is recorded.
- **Source:** The Postern codec contract, kept on 2026-11-23 because the RAM limit on an ESP32 without PSRAM is unchanged.
- **Consequence:** [P-0004](pitfalls.md#p-0004-sbc-first), [P-0005](pitfalls.md#p-0005-no-resample).

### D-0007 UI

- **Status:** Decided
- **Choice:** Previous, Next, Activate, and Back are the only navigation actions. The first boards use buttons and a screen. They do not use touch. The Atom Lite maps those actions later.
- **Source:** Project decision, 2026-11-23. Porta kept one action set across the wheel, the buttons, and the touchscreen. The first Portula boards have no wheel and no touch.
- **Consequence:** [P-0016](pitfalls.md#p-0016-one-navigation-model). The physical key map is [D-0020](#d-0020-button-map).

### D-0008 Seam

- **Status:** Decided
- **Choice:** The screen sends commands. The bridge publishes one snapshot: mode, link, and a short label. PCM stays in the bridge.
- **Source:** Porta's panel/player seam, kept on 2026-11-23 without the player.
- **Consequence:** [P-0017](pitfalls.md#p-0017-ui-seam).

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
- **Choice:** `.cursor/rules/` and `.cursor/hooks/` are part of this tree. Decisions, pitfalls, and operational steps live in `docs/`. A rule only points at them.
- **Source:** Project decision, 2026-11-23. Porta gitignored `.cursor/` because a bootstrap skill held the hook. This tree has no such skill, and the hook was requested in the skeleton.
- **Consequence:** [P-0030](pitfalls.md#p-0030-cursor-text). A fresh clone has the hook.

### D-0014 Jacks

- **Status:** Decided
- **Choice:** Each board's input jack and output jack are confirmed before firmware selects a codec mux. M5 Audio on Porta was not a symmetric pair: TRS in, TRRS out. That is a hypothesis for the Core Basic stack, not a copied GPIO map.
- **Source:** Porta Module Audio, restated on 2026-11-23.
- **Consequence:** [P-0010](pitfalls.md#p-0010-jacks).

### D-0015 Gitignore

- **Status:** Decided
- **Choice:** `tmp/`, the ESP-IDF build directory, `sdkconfig`, `managed_components`, `.venv`, and `.env` are untracked. `tmp/design-notes/` remains scratch and decides nothing.
- **Source:** The Porta and Postern ignore rules, kept on 2026-11-23. There is no `.env` yet and no `env.example`.
- **Consequence:** Do not store a specification only under `tmp/`.

### D-0024 Branch and commit names

- **Status:** Decided
- **Choice:** A topic branch is `category/short-topic`. The default branch is `main` and has no prefix. A commit subject is `type: summary`. Categories and types are listed in [operations](operations.md#git).
- **Source:** Project decision, 2026-11-23. The form comes from the earlier trees. Their categories, release-train names, and product names were not kept.
- **Consequence:** `.cursor/rules/branches.mdc` and `.cursor/rules/commits.mdc`.

## Undecided

### D-0016 Core Basic map

- **Status:** Undecided
- **Question:** Flash size, PSRAM, button GPIOs, speaker versus M5 Audio I2S, I2C addresses, and which cell is the pack, for the 2018.3 Core Basic with M5 Audio and the M5 GO Bottom.
- **Blocks:** Codec and panel code for that profile.

### D-0017 A1S kit

- **Status:** Undecided
- **Question:** Which development kit, which datasheet, the jack wiring, flash size, button GPIOs, and the screen controller and bus.
- **Blocks:** Codec and panel code for that profile. A name from a secondary article is not a datasheet ([P-0024](pitfalls.md#p-0024-a1s-pin-map)).

### D-0018 Atom codec

- **Status:** Undecided
- **Question:** Which codec board. It has to sample a jack and play a jack. A PCM1808 does only the first.
- **Blocks:** Any Atom Lite image beyond the profile name. The scratch fit check does not close this.

### D-0019 Network sender

- **Status:** Undecided
- **Question:** Whether phase 4 is AirPlay, DLNA, or both, and which codecs the sender offers.
- **Blocks:** Phase 4. Porta's receiver list (AirPlay 1, LPCM, WAV PCM, ALAC) was for a player, not for this sender.

### D-0020 Button map

- **Status:** Undecided
- **Question:** Which physical key is Previous, Next, Activate, and Back on each first board, including how three Core Basic keys cover four actions.
- **Blocks:** `input`. The four actions are already decided.

### D-0021 Palette

- **Status:** Undecided
- **Question:** The block colors.
- **Blocks:** Nothing in phase 1 except the final look. A prototype may use interim colors and must be able to drop them.

### D-0022 Power and enclosure

- **Status:** Undecided
- **Question:** The measured rail current, the one pack on each stack, the case, and whether any approval is in scope.
- **Blocks:** A closed case. It does not block a bench image ([P-0020](pitfalls.md#p-0020-brownout)).

### D-0023 Remote

- **Status:** Undecided
- **Question:** Whether this tree has a git remote, and where.
- **Blocks:** Nothing in the skeleton. Do not invent a URL.

### D-0025 Network renderer

- **Status:** Undecided
- **Question:** Whether phase 3 is an AirPlay receiver, a DLNA renderer, or both, and which encodings the first session accepts.
- **Blocks:** Phase 3. AirPlay 2 is not the assumption ([P-0050](pitfalls.md#p-0050-renderer-before-sender)). A DLNA renderer plays a stream a control point names.
