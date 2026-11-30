# Operations

Status: baseline · 2026-11-25

The image is C on ESP-IDF v6.1 ([D-0005](decisions.md#d-0005-framework)). The shell provides `idf.py` for that version and for target `esp32`. The first run installs the chip tools under `~/.espressif` of the user who runs it. The Nix store holds the wrapper, not the toolchain ([P-0042](pitfalls.md#p-0042-install-home)). A passing build is not a flash and not a listening test ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test)).

## Host

Development hosts are Linux. Nix with flakes enabled is required. The shell is `devShells.default` in `flake.nix`, pinned to nixpkgs `nixos-26.05` ([D-0005](decisions.md#d-0005-framework)).

```sh
nix develop
```

Nix evaluates a Git checkout from the files Git tracks. After `git init`, stage `flake.nix` and `flake.lock` before the first `nix develop`. An unstaged edit of `flake.nix` is invisible to the next shell ([P-0031](pitfalls.md#p-0031-untracked-flake)).

The shell replaces `PATH`. Git is in the shell because agent commands and the terminal run inside it ([P-0028](pitfalls.md#p-0028-devshell-path)). There is no shell hook, so nothing rewrites `HOME`, `ZDOTDIR`, or `/root`. Python is not a flake package. The hook does not need one ([D-0012](decisions.md#d-0012-python)). There is no `.venv`. A later third-party import gets a gitignored `.venv` from `uv`, and `pip` stays unused ([P-0027](pitfalls.md#p-0027-pip)). Do not add an ESP-IDF flake that is pinned to an older nixpkgs ([P-0032](pitfalls.md#p-0032-idf-flake)). The nixpkgs `esptool` package stays out. `idf.py` provides `esptool.py` ([P-0047](pitfalls.md#p-0047-esptool)).

## Git

The default branch is `main`. A topic branch is `category/short-topic`: lowercase, kebab-case after the slash, a few words, one concern ([D-0024](decisions.md#d-0024-branch-and-commit-names)). `main` has no category prefix.

| Category | Use |
| --- | --- |
| fw | The image: modes, the codec path, Bluetooth, NVS, `sdkconfig` |
| ui | Buttons, the screen, and the shared action set |
| hw | A board profile, jacks, Kconfig pins, power |
| net | Wi-Fi, AirPlay, or DLNA |
| build | Flake, devshell, devcontainer, editor |
| docs | The specification and `README.md` |
| test | Checks that are not themselves a product change |
| ci | Workflows |
| chore | Repo maintenance that fits no category above |

A commit subject is one line, `type: summary`. The summary is imperative, specific, and has no trailing period. Stay within about 72 characters. Add a body only when the subject cannot say why. A breaking change uses `type!:` and names what breaks.

| Type | Use |
| --- | --- |
| feat | New behavior, a board profile, or a command |
| fix | A bugfix |
| docs | Documentation only |
| refactor | Restructure with the same behavior |
| perf | Speed or size, with the same behavior |
| test | Checks only |
| build | Flake, devshell, devcontainer, or the editor |
| ci | Workflows and CI scripts |
| chore | Repo maintenance that fits no type above |
| revert | Revert an earlier commit |

```text
fw/a2dp-source-sbc
ui/link-status-screen
feat: log the selected board profile from app_main
build: add git to the devshell
```

## Image

From this shell, in the repository root. Each board has its own directory. The log line `board profile:` is the check after a flash.

```sh
idf.py -B build/core-basic \
    -DSDKCONFIG=build/core-basic/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/core-basic/sdkconfig.defaults" \
    set-target esp32
idf.py -B build/core-basic \
    -DSDKCONFIG=build/core-basic/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/core-basic/sdkconfig.defaults" \
    build
idf.py -B build/core-basic \
    -DSDKCONFIG=build/core-basic/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/core-basic/sdkconfig.defaults" \
    -p <port> flash monitor
```

```sh
idf.py -B build/audio-kit \
    -DSDKCONFIG=build/audio-kit/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/audio-kit/sdkconfig.defaults" \
    set-target esp32
idf.py -B build/audio-kit \
    -DSDKCONFIG=build/audio-kit/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/audio-kit/sdkconfig.defaults" \
    build
idf.py -B build/audio-kit \
    -DSDKCONFIG=build/audio-kit/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/audio-kit/sdkconfig.defaults" \
    -p <port> flash monitor
```

`<port>` is the node chosen when the cable is plugged in. This page does not name one. `test/run` builds both directories and does not flash. A bare `idf.py build` writes `build/` and keeps the Kconfig default, Core Basic, without the board flash size. That directory is not one of the two product images.

`idf.py` enters its install through bubblewrap and needs a mount namespace ([P-0041](pitfalls.md#p-0041-fhs-namespace)). The container bind-mounts every host `ttyUSB*` and `ttyACM*` node onto `/dev` while it runs ([P-0040](pitfalls.md#p-0040-serial-device-node)).

Delete a generated `sdkconfig` in that board's build directory after changing `sdkconfig.defaults` or that board's fragment. The generated file is gitignored and it wins ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)).

## Audio Kit pin probe

I2C, the bit clock, the word clock, and ASDOUT are recorded for this kit. The 2026-11-28 line is `asdout result: GPIO35 is toggling.` ([D-0017](decisions.md#d-0017-a1s-kit), [hardware](hardware.md)). `probe/` is a bench pass of this image ([D-0029](decisions.md#d-0029-a1s-pin-probe)). It stays off in `sdkconfig.defaults`. `test/run` does not build it ([P-0062](pitfalls.md#p-0062-a1s-pin-probe)).

The pass scans both I2C pairs. It then programs the ES8388 at `0x10` on SDA GPIO33 and SCL GPIO32 and listens while the codec is serial master. After that it drives BCLK on GPIO27 and LRCK on GPIO25 and counts edges on GPIO35. It does not clock GPIO5. MCLK is GPIO0. DSDIN, ShutDown on GPIO21, the LEDs, and the Waveshare wires stay undriven. GPIO0 is released after the ASDOUT count ([P-0052](pitfalls.md#p-0052-audio-kit-gpio0)). Leave KEY6 up during the master listen, while GPIO5 is an input. Leave the Waveshare module unplugged, including when RST is tied to the header reset pin. A wire on GPIO18, GPIO23, GPIO5, GPIO32, GPIO33, or GPIO27 loads the scan. DIP position 1 is the only GPIO13 position that is ON when KEY2 is the key. That read is not the product DIP. Positions 2 and 4 both on would short TF DATA3 to the MTCK header. Leave the card out at reset: DATA2 is GPIO12, and GPIO12 high at reset selects 1.8 V flash ([P-0091](pitfalls.md#p-0091-audio-kit-dip)). The product cable puts CS on JTAG MTCK, GPIO13, and the product DIP is 00110 from position 1 ([D-0033](decisions.md#d-0033-audio-kit-dip)). CLK stays GPIO14. The pass does not drive GPIO13. The word-clock pin is not on this switch.

This kit's probe image header is 8 MB, from the 8192k boot reading. Chip revision v3.1 is recorded in [hardware](hardware.md). A `sdkconfig` left in `build/a1s-pin-probe/` from before that line still says 2 MB and wins ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)). Delete that directory before the next probe build. The Core Basic build does not use this flash size.

The shared codec sequence leaves the ES8388 in slave mode, register 8 equal to `0x00`, and register 0 equal to `0x16`. Bit 6 of that byte is LRCM, and Rev 5.0 disables ALRCK while both ADCs are powered down. Register 3 defaults to `0xFC`, so the 2026-11-27 listen counted GPIO25 in that state. This pass writes register 8 as `0x80`, drives MCLK on GPIO0, clears register 3, and counts GPIO27, GPIO5, and GPIO25. If GPIO27 is moving and GPIO25 is not, it writes register 4 as `0x00`, which powers both DACs and leaves the outputs off, and counts GPIO27 and GPIO25 again. The log prints `master result:` and `word result:`. Leave KEY6 up during that count. Register 8 returns to `0x00`, and register 4 returns to `0xC0` when the DAC was powered, before the ASDOUT count.

The ASDOUT count keeps one I2S master running, BCLK on GPIO27 and LRCK on GPIO25. Register 43 is written as `0x80` while register 2 is still the hold value `0xF3`. After the clocks are running, register 15 is written as `0x00` (soft ramp off, mute off), register 14 as `0x00` (both high-pass filters off), register 3 as `0x00`, and registers 16 and 17 as `0x00` (0 dB). Those writes are tried again until register 3 and register 14 read back. Only then is register 2 released to `0x55`. Bit 7 stays clear. Leaving register 2 held, or leaving register 43 at its default, holds ASDOUT low ([P-0065](pitfalls.md#p-0065-asdout-level), [P-0077](pitfalls.md#p-0077-same-lrck), [P-0082](pitfalls.md#p-0082-level-retry)). The volume registers default to `0xC0`, which is −96 dB, and the ramp moves 0.5 dB per 4 LRCK, so a zero code also holds ASDOUT low. It then selects LINPUT1/RINPUT1 and LINPUT2/RINPUT2 on that same clock. A tone into J1 is optional. The ADC offset with the high-pass off is a large code. The log prints `asdout result:`.

Use the kit's UART socket, and only when that board is the one on the cable. From this shell, in the repository root:

```sh
idf.py -B build/a1s-pin-probe \
    -DSDKCONFIG=build/a1s-pin-probe/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;probe/sdkconfig.defaults" \
    set-target esp32
idf.py -B build/a1s-pin-probe \
    -DSDKCONFIG=build/a1s-pin-probe/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;probe/sdkconfig.defaults" \
    build
idf.py -B build/a1s-pin-probe \
    -DSDKCONFIG=build/a1s-pin-probe/sdkconfig \
    -p <port> flash monitor
```

`<port>` is the node chosen when the cable is plugged in. This page does not name one. The pass prints `result:` for I2C, then `master result:`, then `word result:`, then `asdout result:`. One label, answered at `0x10` or `0x11` on both passes while the other pair is silent, is a reading of that pair. The bit clock is the `master result:` line. The word clock is the `word result:` line. ASDOUT is the `asdout result:` line. Press one key at a time after the bit-clock lines and keep the level changes. GPIO36 and GPIO39 have no internal pull-up, so KEY1 and the jack switch can sit at either level until the contact moves.

That log is a reading. [D-0017](decisions.md#d-0017-a1s-kit) already assigned the second label from the record in [hardware](hardware.md). Flash `build/audio-kit` to put the product image back. Do not point that build at `build/a1s-pin-probe`.

## AAC heap probe

The Core Basic diagnostics during an SBC stream read a free heap moving through the 140000s, a minimum of 140116, and a largest block of 110592. That watermark is the SBC encoder already open. This pass opens the AAC encoder once on that board and logs the same three numbers ([D-0031](decisions.md#d-0031-aac-heap-probe), [P-0085](pitfalls.md#p-0085-aac-heap-probe)). It stays off in `sdkconfig.defaults`. `test/run` does not build it. The build directory is `build/aac-heap-probe/`. This file does not set a flash size, and it is not the Audio Kit probe.

The pass stays on the product path. After Bluetooth is up it logs `aac-heap: armed`. On the first SBC stream, after `sbc air`, the encoder task opens one AAC encoder at 44.1 kHz, stereo, 16-bit, 128 kbit/s, without an ADTS header. It logs `before`, `open ok` or `open failed`, one silent frame, and `closed`, each with the free heap, the minimum, and the largest block. It then closes that encoder and the SBC stream continues. A later stream in the same boot does not open it again. The first frames of that first stream wait for the open. The product image does not.

```sh
idf.py -B build/aac-heap-probe \
    -DSDKCONFIG=build/aac-heap-probe/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;probe/sdkconfig.aac-heap" \
    set-target esp32
idf.py -B build/aac-heap-probe \
    -DSDKCONFIG=build/aac-heap-probe/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;probe/sdkconfig.aac-heap" \
    build
idf.py -B build/aac-heap-probe \
    -DSDKCONFIG=build/aac-heap-probe/sdkconfig \
    -p <port> flash monitor
```

`<port>` is the node chosen when the Core Basic is the board on the cable. Flash this at the Core Basic, connect the headset, and let the stream start. The 2026-11-28 lines, after `sbc air 44100 Hz bitpool 35`, are recorded in [roadmap](roadmap.md): `before` free 145868 minimum 145864 largest 110592, `open ok` free 91656 minimum 91620 largest 90112 input 4096 output 1736, `frame ok` free 85744 minimum 81368 largest 81920 bytes 371, `closed` free 145672 minimum 81352 largest 110592. The same boot logged `pcm peak 396`. Those lines do not register an AAC endpoint, and they are not a passed session. Flash this repository root again, with the product `sdkconfig`, to put the product image back. Do not point that build at `build/aac-heap-probe`.

## Devcontainer

The container is optional. The flake is still the environment, and the host shell is unchanged when Docker is never opened. Ubuntu 26.04 is the user session. Opening the folder asks which profile: **portula (NixOS host)**, **portula (Nix host)**, or **portula (Other host)**. NixOS and Nix bind the host store and do not install a second Nix. Other keeps a private Nix in the volume `portula-devcontainer-nix` and installs Nix 2.35.4 only when that volume has no profile for this uid ([P-0038](pitfalls.md#p-0038-floating-nix-installer)).

Each profile adds `SYS_ADMIN` and `seccomp=unconfined` so `idf.py` can create its mount namespace. The host `/dev` is mounted at `/host-dev`. While the container runs, `serial-link.sh` bind-mounts every `ttyUSB*` and `ttyACM*` node onto `/dev` and does not open it. Majors 188 and 166 are allowed. On NixOS, import `.devcontainer/nixos-host/serial-udev.nix` so the session user can open the node. The checkout is bind-mounted at `/workspace` ([P-0039](pitfalls.md#p-0039-checkout-path)).

`sandbox = false` is written only into the container home, and only when the daemon socket is absent ([P-0033](pitfalls.md#p-0033-container-sandbox)).

## Editor

`.vscode/` is local and gitignored ([D-0028](decisions.md#d-0028-ide-files)). A local `settings.json` defines **Nix Develop** as a login `zsh` that runs `nix develop`. The image installs that `zsh`. The flake does not. `/usr/local/bin/nix` runs the host client and does not put the NixOS userland on `PATH`. Do not start an interactive devshell zsh with no startup file ([P-0043](pitfalls.md#p-0043-zsh)).

Required extensions ([D-0011](decisions.md#d-0011-devcontainer)):

| Extension | Why |
| --- | --- |
| `jnoortheen.nix-ide` | Nix flake |
| `editorconfig.editorconfig` | Shared indentation |
| `DavidAnson.vscode-markdownlint` | Markdown |
| `yzhang.markdown-all-in-one` | Markdown editing |
| `ms-vscode.cpptools` | The firmware sources |
| `ms-vscode.vscode-serial-monitor` | Serial logs |
| `ms-python.python` | The agent hook. The flake does not provide its interpreter ([D-0012](decisions.md#d-0012-python)) |

The Espressif VS Code extension is not required. The shell already provides `idf.py`. That extension installs a second copy.

## Agent hook

`.cursor/` is local and gitignored ([D-0028](decisions.md#d-0028-ide-files)). A clone has no hook. On a machine that keeps the local hook, `hooks.json` rewrites agent shell commands into `nix develop` unless `IN_NIX_SHELL` is already set or the command already contains `nix develop -c` ([P-0029](pitfalls.md#p-0029-hook-reentry)). The script is `.cursor/hooks/nix-develop.py`. It is standard-library Python. The process that launches it supplies `python3`.

The hook is `preToolUse` on the Shell tool. `beforeShellExecution` cannot change the command, so the hook is not attached there.

Restore check:

```sh
printf '%s' '{"tool_name":"Shell","tool_input":{"command":"echo hi","working_directory":"."}}' \
  | .cursor/hooks/nix-develop.py
```

The printed command contains `IN_NIX_SHELL` and `nix develop -c`. A command that already contains `nix develop -c` is left unchanged.

## Rules

On a machine that keeps `.cursor/rules/`, those files apply in every session. They point at this suite. They are not a second copy of it ([P-0030](pitfalls.md#p-0030-cursor-text)).

## GitHub

`.github/workflows/test.yml` runs `test/run` on a GitHub-hosted Ubuntu runner ([D-0027](decisions.md#d-0027-github-checks)). That command compiles and runs the host suite, then builds the image with `idf.py`. The runner installs Nix, then enters `nix develop`. It does not install ESP-IDF with apt. The host compiler is the one already inside that environment ([P-0059](pitfalls.md#p-0059-host-suite)). Hosted Ubuntu may block the mount namespace `idf.py` needs, so the job clears that restriction for the run ([P-0041](pitfalls.md#p-0041-fhs-namespace), [P-0058](pitfalls.md#p-0058-runner-namespace)). The job may restore `~/.espressif` from the action cache for that runner home. It does not commit that tree ([P-0042](pitfalls.md#p-0042-install-home)). A green run is not a flash and not a listening test ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test)).

How to change the tree is [CONTRIBUTING.md](../CONTRIBUTING.md). How to report a vulnerability is [SECURITY.md](../SECURITY.md). This page does not name a remote ([D-0023](decisions.md#d-0023-remote)).

## What this phase does not do

- It does not select a baud rate or a flash offset.
- It does not flash a board by itself.
- It does not treat the host suite or `idf.py build` as a listening test ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test), [P-0059](pitfalls.md#p-0059-host-suite)).
