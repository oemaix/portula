# Pitfalls

Status: baseline · 2026-11-25

Open entries are binding. Do not delete an entry. Mark it resolved, with the reason, when it stops applying. New entries take the next id and are added in the same change that discovered them.

These ids belong to Portula. Porta and Postern keep their own numbers. An entry here is the lesson that still binds this product, written again so this tree stands alone.

Agents read this file before design or implementation work, and they add to it when a new trap shows up. The Cursor rule is only a reminder. This file is the copy that stays in git.

## Open

### P-0001 Spotify stays halted

- **Status:** Open
- **Avoid:** Do not add Spotify, librespot, cspot, the Web Playback SDK, or the partner embedded SDK. Do not vendor Porta's firmware or Postern's component to get a player.
- **Why:** Porta reaches login and the track name. The access point then refuses the legacy audio key (`audio key error 0 1`, packet `0x0E`), so no samples are decoded. That refusal is upstream, and this project exists because of it ([D-0002](decisions.md#d-0002-jobs)). The Connect implementation traps (client hello, Diffie-Hellman length, civetweb, credential file) stay in the Porta suite. They are not a reason to link that library here.

### P-0002 One radio

- **Status:** Open
- **Avoid:** Do not start Wi-Fi and Classic Bluetooth in the same mode. Do not add a second module so both can stay up.
- **Why:** They share one radio and coexist poorly at audio rates. Porta split them across the Core2 and the Stamp Pico because a player needed both. Portula's jobs are alternatives ([D-0004](decisions.md#d-0004-one-image)).

### P-0003 Classic Bluetooth

- **Status:** Open
- **Avoid:** Do not set the target to ESP32-S3 or to a C or H series chip.
- **Why:** ESP-IDF lists Bluetooth Classic on the original ESP32. A2DP needs Classic Bluetooth. Checked for Postern on 2026-10-28 and kept for every board named here ([D-0005](decisions.md#d-0005-framework)).

### P-0004 SBC first

- **Status:** Open
- **Avoid:** Do not treat AAC as the first Bluetooth codec to bring up. Do not treat a linked AAC encoder as a passed session.
- **Why:** An ESP32 without PSRAM can run out of RAM with an AAC encoder plus A2DP. The 2017 Core sheet has no PSRAM. The Atom Lite page lists none. The Audio Kit datasheet V1.1 states 64 Mbit of PSRAM, and that figure is not a measurement of free heap. SBC is the session that has to pass ([D-0006](decisions.md#d-0006-pcm)). On 2026-11-28, during an SBC stream on the Core Basic, diagnostics showed the free heap moving through the 140000s, the minimum steady at 140116, and the largest block steady at 110592. That is the watermark with the SBC encoder already open. The same day the `aac-heap` pass opened the encoder beside that SBC encoder ([D-0031](decisions.md#d-0031-aac-heap-probe), [roadmap](roadmap.md)). Before the open: free 145868, minimum 145864, largest 110592. Open ok: free 91656, minimum 91620, largest 90112, input 4096, output 1736. One silent frame ok: free 85744, minimum 81368, largest 81920, 371 bytes. After close: free 145672, minimum 81352, largest 110592. The largest block came back. The minimum stays 81352 for the rest of that boot. That pass does not by itself make a passed session. The source registers AAC and SBC after that record. A heard AAC stream is still the session ([P-0086](#p-0086-aac-source)).

### P-0005 No resample

- **Status:** Open
- **Avoid:** Do not resample on this chip. Do not apply a new sample rate to a stream that is already running.
- **Why:** The only rates are 44.1 kHz and 48 kHz ([D-0006](decisions.md#d-0006-pcm)). A2DP has already negotiated the codec. Stop, then start at the other legal rate.

### P-0006 External codec

- **Status:** Open
- **Avoid:** Do not leave `BT_A2DP_USE_EXTERNAL_CODEC` unset once this image encodes A2DP. Do not register AAC without an SBC endpoint.
- **Why:** The flag removes Bluedroid's built-in SBC encoder. The PCM callback then has nothing to feed. Postern registered an external encoder and kept SBC as the endpoint that must work. Set the flag in the same change that starts the source, not in this skeleton.

### P-0007 A2DP callback

- **Status:** Open
- **Avoid:** Do not block inside the A2DP source data callback.
- **Why:** That callback runs on the Bluetooth task. A wait for I2S while the codec has not started the bit clock stalls the controller. Encoding runs on its own task. Missed samples are silence.

### P-0008 Encoder task

- **Status:** Open
- **Avoid:** Do not delete the encoder task, and do not close its encoder from another task.
- **Why:** `esp_audio_enc_open` and `i2s_channel_read` cannot be aborted. `vTaskDelete` during those calls can corrupt the heap or the I2S driver. The task checks a stop flag after each call and frees the encoder itself.

### P-0009 Input-only GPIO

- **Status:** Open
- **Avoid:** Do not use GPIO34, GPIO35, GPIO36, GPIO37, GPIO38, or GPIO39 as an output.
- **Why:** On the ESP32 those pins are input-only. A data output assigned to one of them never drives. The Core face buttons are GPIO39, GPIO38, and GPIO37. Audio Kit KEY1 is GPIO36.

### P-0010 Jacks

- **Status:** Open
- **Avoid:** Do not treat the two 3.5 mm jacks on a codec board as a symmetric line-in and line-out pair.
- **Why:** Module Audio (M144) wires the TRS jack as microphone only and the TRRS jack as headphone output plus microphone. On the Audio Kit V2.2 schematic, J1 is the stereo line input and J2 is the headphone output. The two onboard microphones are a third input. Phase 1 on that board uses J1 ([D-0014](decisions.md#d-0014-jacks), [hardware](hardware.md)).

### P-0011 Foreign pins

- **Status:** Open
- **Avoid:** Do not copy Core2, Stamp Pico, or Atom Lite GPIO numbers into another board's profile. Do not copy the Waveshare wiki's Raspberry Pi, STM32, or Arduino pin tables onto the Audio Kit.
- **Why:** The same GPIO index on two modules is not the same net. Those wiki columns are the demo boards' pins. Profiles carry their own Kconfig. Unset means the bus stays closed ([software](software.md), [D-0026](decisions.md#d-0026-audio-kit-screen)).

### P-0012 One clock master

- **Status:** Open
- **Avoid:** Do not let the ESP32 and the codec both drive the I2S bit clock and word clock.
- **Why:** Two masters on one wire is not a link. Share a ground. Where the codec needs a master clock the ESP32 cannot produce, the codec is master and the ESP32 is slave. The Atom Lite candidate is that case ([hardware](hardware.md)).

### P-0013 I2C

- **Status:** Open
- **Avoid:** Do not add an I2C device without scanning the assembled stack. Do not treat the internal pull-ups as the bus pull-ups. Do not pull SDA or SCL up to 5 V.
- **Why:** A module that should stack can still collide. SDA and SCL are open-drain. External pull-ups go to 3.3 V. Porta's Core2 address list is not this board's map.

### P-0014 I2C IRAM

- **Status:** Open
- **Avoid:** Do not set `CONFIG_I2C_ISR_IRAM_SAFE` while a callback from that interrupt calls a driver that is not in IRAM.
- **Why:** Postern's register callbacks called `i2c_slave_write` and were not placed in IRAM. This image is expected to be the I2C controller, and the ban still holds for any callback that is not in IRAM.

### P-0015 Phase creep

- **Status:** Open
- **Avoid:** Do not implement phase 3 or phase 4 work in phase 2. Do not implement phase 4 work in phase 3. Do not run the A2DP source and the A2DP sink as one session. Do not add Wi-Fi or card playback in this phase. Do not start the Atom Lite drivers while that board is unbuilt.
- **Why:** [D-0009](decisions.md#d-0009-phases). Landing a later phase early freezes a guess. The Audio Kit profile is assigned ([D-0017](decisions.md#d-0017-a1s-kit)). Phase 1 and phase 2 are both in this image, and each is its own mode ([P-0094](#p-0094-sink-role)). A heard run of line-to-Bluetooth and Bluetooth-to-the-jack is still the bench ([D-0003](decisions.md#d-0003-boards)). The bench pass does not replace that assignment ([D-0029](decisions.md#d-0029-a1s-pin-probe)). The AAC heap pass records the open and does not register the endpoint ([D-0031](decisions.md#d-0031-aac-heap-probe)).

### P-0016 One navigation model

- **Status:** Open
- **Avoid:** Do not add touch, a Previous key, or a per-screen shortcut that bypasses Back, Next, and Activate.
- **Why:** [D-0007](decisions.md#d-0007-ui). A second model drifts the moment a screen is added. Next wraps, so the previous stop is reached by continuing. Back is the left key. That binding is [D-0020](decisions.md#d-0020-button-map), not a long press and not a private shortcut.

### P-0017 UI seam

- **Status:** Open
- **Avoid:** Do not call the codec, I2S, Bluetooth, or Wi-Fi from `input` or `ui`. Do not put PCM in the snapshot.
- **Why:** [D-0008](decisions.md#d-0008-seam). The image is one ESP-IDF application. A widget toolkit or a second process spends the RAM the session needs and gives the screen another way to reach the codec.

### P-0018 Panel paint

- **Status:** Open
- **Avoid:** Do not paint a 320×240 frame from the main task. Do not decide the color of every pixel in a loop on that task. Do not leave `CONFIG_ESP_MAIN_TASK_STACK_SIZE` at 3584 once a panel is brought up.
- **Why:** On the Core2 the first paint overflowed 3584 bytes and the chip reboot-looped (`A stack overflow in task main`). A per-pixel walk took seconds and blocked input. Blocks are filled as areas. This ESP32's LCD SPI cannot DMA from PSRAM. `sdkconfig.defaults` sets 16384 so the first panel change does not repeat that overflow. Re-measure on the Core Basic panel, which is 320×240 SPI. The Audio Kit panel is the Waveshare module ([D-0026](decisions.md#d-0026-audio-kit-screen)). The pins are assigned ([D-0017](decisions.md#d-0017-a1s-kit)). Re-measure on that panel when the kit image is flashed. Do not copy the Core2 GPIO map with the stack size.

### P-0019 Leftover sdkconfig

- **Status:** Open
- **Avoid:** Do not keep a generated `sdkconfig` after changing `sdkconfig.defaults`.
- **Why:** The generated file is gitignored and it is loaded after the defaults, so a stale value wins. Delete it before the next image build.

### P-0020 Brownout

- **Status:** Open
- **Avoid:** Do not treat a brownout or a random reboot as unexplained while the radio and I2S are both running and the pack current is still unmeasured. Do not write a guessed milliamp limit into the tree and call it the measurement. Do not refuse to start the bench image for lack of that number.
- **Why:** The combined load can brown out the supply. The failure looks like a random reboot. When it shows up, this is the first cause to check ([D-0022](decisions.md#d-0022-power-and-enclosure)).

### P-0021 Parallel cells

- **Status:** Open
- **Avoid:** Do not tie a cell in the Core, a cell in the GO Bottom, and any other pack together as one battery.
- **Why:** Each charger has its own cell. Paralleling them cooks a cell. One pack has to be named before a case is closed. Base Bottom v1.1 and Base Dual 16340 both tie their cell to bus pin 30, the same node as the Core cell ([hardware](hardware.md), [D-0030](decisions.md#d-0030-core-pack)).

### P-0022 Speaker and codec

- **Status:** Open
- **Avoid:** Do not drive the board speaker and the module codec at the same time until the pin map shows two I2S peripherals.
- **Why:** On the Core2 the internal speaker used the M-Bus I2S pins the codec needs. The 2017 Core sheet is not that board: its speaker is the GPIO25 DAC and an NS4148 ([hardware](hardware.md)). Leave that speaker off until a profile turns it on. It is a second analog output, and it is not permission to ignore the M5GO Bottom short on the I2S pins ([P-0051](#p-0051-audio-and-go-bottom)).

### P-0023 ADC only

- **Status:** Open
- **Avoid:** Do not use a PCM1808, or any ADC without a DAC, as the codec for phase 2.
- **Why:** Phase 2 plays the jack. The 2026-11-01 Atom Lite note selected a PCM1808 for line in only. That part does not become the product codec ([D-0018](decisions.md#d-0018-atom-codec)).

### P-0024 A1S pin map

- **Status:** Open
- **Avoid:** Do not invent ESP32-A1S pins, jack wiring, flash size, or a codec address from a secondary article.
- **Why:** The V2.2 schematic and the V1.1 datasheet are in `docs/3rd-party/` and they are this board. Figure 7 of the module specification is a blurred schematic and it labels the bit clock and the I2C pair twice ([hardware](hardware.md)). Both labels stay written down. The second label is the profile ([D-0017](decisions.md#d-0017-a1s-kit)). An unset profile does not open a bus.

### P-0025 Pairing needs the screen

- **Status:** Open
- **Avoid:** Do not connect to the first discoverable rendering device. Do not answer pairing with PIN `1234` or with SSP Just Works and call that the product.
- **Why:** Postern did that because the Stamp Pico has no display. The first Portula boards have a screen. The listener activates a row ([UC-02](use-cases.md#uc-02-pair-headphones)). The Atom Lite has no screen. Its pairing stays inside the same three actions when that board is in scope, and it is not designed by copying the open PIN.

### P-0026 Grove 5 V

- **Status:** Open
- **Avoid:** Do not connect the red Grove wire to a GPIO or to a 3.3 V pin.
- **Why:** Grove red is 5 V. ESP32 GPIOs are not 5 V tolerant. The Atom Lite header brings that pin out. Signal wires stay at 3.3 V.

### P-0027 pip

- **Status:** Open
- **Avoid:** Do not add `python3`, `uv`, or `pip` to the flake because the hook or `idf.py` exists. Do not `pip install` into the devshell, a user site, or a project `.venv`.
- **Why:** [D-0012](decisions.md#d-0012-python). The hook is started by the host `python3`. `idf.py` keeps Python inside `~/.espressif`. A `.venv`, when one is required, is created with `uv`, and the flake does not carry `uv` until that day. That directory must not be the ESP-IDF Python tree.

### P-0028 Devshell PATH

- **Status:** Open
- **Avoid:** Do not call a host tool from an agent command and assume it is still on `PATH`.
- **Why:** `nix develop` replaces `PATH`. If a command needs a tool, add it to `flake.nix`. Absolute host paths are a last resort and should be called out in the change.

### P-0029 Hook reentry

- **Status:** Open
- **Avoid:** Do not wrap a command that already contains `nix develop -c`, and do not enter a second devshell when `IN_NIX_SHELL` is set.
- **Why:** On a machine that has the local agent hook, it runs on every Shell command ([D-0028](decisions.md#d-0028-ide-files)). Nesting two devshells hides the command.

### P-0030 Cursor text

- **Status:** Open
- **Avoid:** Do not put the only copy of a decision, a pitfall, or an operational step under `.cursor/`.
- **Why:** Other participants may not use Cursor. `.cursor/` and `.vscode/` are gitignored ([D-0028](decisions.md#d-0028-ide-files)). They point at `docs/`. They do not replace it.

### P-0031 Untracked flake

- **Status:** Open
- **Avoid:** Do not expect `nix develop` to see a file that Git does not track. Do not edit `flake.nix` and leave the edit unstaged.
- **Why:** In a Git checkout, Nix copies the files Git knows about. After `git init`, `flake.nix` is invisible until `git add`. The agent hook then fails closed in practice: every Shell command tries to enter a devshell that cannot be evaluated.

### P-0032 IDF flake

- **Status:** Open
- **Avoid:** Do not import a third-party ESP-IDF Nix flake that is pinned to an older nixpkgs. Do not build this image with the nixpkgs `rustc` or with an esp-hal crate.
- **Why:** This shell is nixpkgs 26.05. `idf.py` comes from espidf-nix followed to that pin ([D-0005](decisions.md#d-0005-framework)). Porta's esp-rs rustc was for the Core2 player. It is not this image.

### P-0033 Container sandbox

- **Status:** Open
- **Avoid:** Do not copy `sandbox = false` from the container Nix config onto a host Nix install.
- **Why:** Single-user Nix inside Docker often cannot use the user-namespace sandbox. `realize.sh` writes that line only into the container home, and only when the daemon socket is absent. The host keeps its own sandbox.

### P-0034 Ubuntu uid

- **Status:** Open
- **Avoid:** Do not `useradd` at uid 1000 while the image account `ubuntu` still holds it. Do not leave the `users` group on gid 100.
- **Why:** `ubuntu:26.04` already has user and group `ubuntu` at 1000:1000. `groupadd --gid 1000` then exits 4 and the image build stops. The empty `users` group occupies gid 100. `.devcontainer/Dockerfile` deletes that account and that group, then creates `dev`.

### P-0035 Container uid

- **Status:** Open
- **Avoid:** Do not turn `updateRemoteUserUID` off. Do not `chown` the workspace. Do not write `safe.directory` into the host gitconfig. Do not pass `$USER` to `postCreateCommand`.
- **Why:** `updateRemoteUserUID` rewrites `dev` to the host uid and primary gid. Rootless Docker shows that host user as uid 0 inside the mount. `.devcontainer/realize.sh` then runs `usermod -o` so `dev` shares uid 0 with root and the editor can save. The home stays `/home/dev`. `postCreateCommand` is not a login, so `$USER` is empty. `git-identity.sh` writes a container-local `~/.gitconfig` that includes the host file and sets `safe.directory` to `/workspace`.

### P-0036 Host Nix store

- **Status:** Open
- **Avoid:** Do not `chown` a host store. Do not `chown -R` the private volume. Do not write `sandbox = false` into the host `nix.conf`. Do not prepend `/run/current-system/sw/bin` to the shell `PATH`. Do not take the first profile under `/nix/var/nix/profiles/per-user/`.
- **Why:** NixOS and Nix bind the host store and use its daemon. The store's objects belong to that daemon. Other chowns only the empty `/nix` directory so the installer can write it. `/usr/local/bin/nix` execs the NixOS client, then the default profile, then the per-user profile owned by this uid. It does not put the NixOS userland on `PATH`.

### P-0037 One profile per host

- **Status:** Open
- **Avoid:** Do not bind-mount the host `/nix` from **portula (Other host)**. Do not give the volume `portula-devcontainer-nix` to **portula (NixOS host)** or **portula (Nix host)**.
- **Why:** A host with no `/nix` makes Docker create an empty directory when that path is bind-mounted, and the shell is gone. Other uses the named volume and installs a private Nix there. `require-host.sh` refuses the wrong profile.

### P-0038 Floating Nix installer

- **Status:** Open
- **Avoid:** Do not install Nix in the image. Do not install Nix on the NixOS or Nix profiles. Do not fetch `https://nixos.org/nix/install`.
- **Why:** Those two profiles bind the host store. A second Nix there fights the host daemon. The Other profile runs `https://releases.nixos.org/nix/nix-2.35.4/install` with `--no-daemon` into `portula-devcontainer-nix`, and only when that volume has no profile for this uid. The unversioned installer URL changes across rebuilds.

### P-0039 Checkout path

- **Status:** Open
- **Avoid:** Do not hardcode `/workspaces/portula` or the host directory name. Do not leave the checkout on the default `/workspaces/<name>` mount.
- **Why:** `workspaceMount` bind-mounts the checkout at `/workspace`, which is also the image `WORKDIR`. A clone under another name still lands there.

### P-0040 Serial device node

- **Status:** Open
- **Avoid:** Do not `mknod` the serial node inside the container. Do not mount the host `/dev` on the container `/dev`. Do not bind one host device inode with `--device`. Do not symlink a host tty into `/dev`. Do not `--group-add dialout`. Do not make the host nodes world-writable. Do not name a baud rate or a flash offset in `devcontainer.json`. Do not treat a `uaccess` tag on the parent USB device as access to the tty node. Do not put that tag in `99-local.rules`. Do not mount only `ttyUSB0` and `ttyACM0`. Do not open the host tty from the serial scan.
- **Why:** The bench nodes are `ttyUSB*` (major 188) and `ttyACM*` (major 166). Rootless Docker maps container uid 0 to the host user, then drops the host supplementary groups. `mknod` in that user namespace returns EPERM. A `--device` bind is one host inode and disappears when the cable is unplugged. Each profile bind-mounts the host `/dev` at `/host-dev`. `.devcontainer/serial-link.sh` bind-mounts each matching node onto `/dev` and repeats the scan while the container runs. `idf.py` opens that path from bubblewrap. The sandbox bind-mounts `/host-dev` with `nodev`, so a symlink open returns EACCES. The node on the container `/dev` tmpfs is reached through `--dev-bind`. Opening the node from the scan toggles modem lines and resets the board. `.devcontainer/nixos-host/serial.rules` sets mode `0660`, group `dialout`, and `TAG+="uaccess"` on every such node, in a file named `70-serial-uaccess.rules`. `73-seat-late.rules` schedules the ACL builtin, and a tag added from `99-local.rules` arrives too late. A tag on the parent USB device does not apply to the tty node.

### P-0041 FHS namespace

- **Status:** Open
- **Avoid:** Do not drop espidf-nix because bubblewrap failed in one container. Do not replace it with an ESP-IDF flake pinned to an older nixpkgs.
- **Why:** `idf.py` runs inside `buildFHSEnv`. That needs a new mount namespace. A container that forbids it stops at `bwrap: Creating new namespace failed`. Each profile adds `SYS_ADMIN` and `seccomp=unconfined`. A running container does not gain that until it is rebuilt.

### P-0042 Install home

- **Status:** Open
- **Avoid:** Do not expect one `~/.espressif` tree to work under a different home. Do not commit `~/.espressif` or `~/.cache/espidf-nix`. Do not rewrite the activation script to one absolute path. Do not point an ESP-IDF install at an unpinned tag.
- **Why:** The installer writes absolute paths into the activation script and the virtualenv shebangs. That home is the home of the user who runs `idf.py`. In the container it is `/home/dev`, not the host home, and the shell does not bind one tree onto the other. The Nix store holds the wrapper, not the Xtensa toolchain.

### P-0043 Zsh

- **Status:** Open
- **Avoid:** Do not start the interactive devshell zsh with no startup file. Do not add a `shellHook` that exports an empty `ZDOTDIR`.
- **Why:** Nix's zsh loads `zsh/newuser` when `.zshrc` is missing. As uid 0 that installer returns 1, so a following `exit` closes the terminal with status 1. This flake has no `shellHook`. The terminal starts a login `zsh`, then `nix develop`. The image installs that `zsh`. The flake does not.

### P-0044 One image

- **Status:** Open
- **Avoid:** Do not add a second application, an example image, a `firmware/` tree, or another `main/` beside the repository root.
- **Why:** This repository is the image ([D-0004](decisions.md#d-0004-one-image)). Another `main` becomes a second product. The Audio Kit pin probe is a default-off Kconfig of this image ([D-0029](decisions.md#d-0029-a1s-pin-probe)).

### P-0045 Build is not a listening test

- **Status:** Open
- **Avoid:** Do not treat `idf.py build` as a flash, and do not treat a flashed boot log as proof that audio left the jack.
- **Why:** The skeleton logs a board profile. Hearing the bridge is a later test, on a board, with a cable. This page names neither a port nor a baud rate.

### P-0046 Wi-Fi memory

- **Status:** Open
- **Avoid:** Do not copy Porta's cspot Wi-Fi buffer counts into this image. Do not call `esp_wifi_init` with `wifi_task_stack_size` left at 0. Do not turn Wi-Fi IRAM optimization on as a default.
- **Why:** Those counts were what remained after a panel bounce buffer and a Connect stack. This image has neither. A stack size of 0 makes the Wi-Fi task create fail with `ESP_ERR_NO_MEM`. Measure this image when the phase 3 renderer starts. That mode still does not run beside A2DP ([P-0002](#p-0002-one-radio)).

### P-0047 esptool

- **Status:** Open
- **Avoid:** Do not add the nixpkgs `esptool` package to the flake.
- **Why:** `idf.py` provides `esptool.py` ([D-0005](decisions.md#d-0005-framework)). A second copy is a second toolchain.

### P-0048 Secrets file

- **Status:** Open
- **Avoid:** Do not commit `.env`. Do not read it into a chat, a doc, or a log. Do not invent Wi-Fi keys or account secrets for the skeleton.
- **Why:** There is no secrets file yet ([D-0015](decisions.md#d-0015-gitignore)). `.cursorignore` lists `.env`. A later phase that needs keys adds `env.example` with the names only.

### P-0049 NVS

- **Status:** Open
- **Avoid:** Do not erase NVS on every boot. Do not ignore `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`.
- **Why:** Erase drops the paired address. Those two errors are the ones that need one erase and a second `nvs_flash_init`. `app_main` follows that on the Core Basic profile ([software](software.md)).

### P-0050 Renderer before sender

- **Status:** Open
- **Avoid:** Do not implement the phase 4 line sender inside phase 3. Do not treat AirPlay 2 as the renderer or as the sender. Do not add a decoder so the renderer can accept every format a peer might send. Do not describe a DLNA renderer as a mirror of the phone's current audio.
- **Why:** Phase 3 plays one received stream on the jack. Phase 4 sends the jack outward ([D-0009](decisions.md#d-0009-phases)). AirPlay 2 pairing and encryption have no open stack that fits this chip. A DLNA renderer fetches a URL a control point names. The first session stays 16-bit stereo at 44.1 kHz or 48 kHz ([D-0006](decisions.md#d-0006-pcm)). Which protocol phase 3 speaks is [D-0025](decisions.md#d-0025-network-renderer).

### P-0051 Audio and GO Bottom

- **Status:** Open
- **Avoid:** Do not stack Module Audio (M144) on the M5GO Bottom (A014) and treat the I2S pins as free. Do not "leave the lamps off" and call the short fixed.
- **Why:** A014 ties an infrared LED to GPIO13, SK6812 data to GPIO15, and a MAX4466 output to GPIO34 through 0 Ω. With M144 on side A those are SCLK, DOUT, and DIN ([D-0016](decisions.md#d-0016-core-basic-map), [hardware](hardware.md)). The microphone amplifier drives the wire. With A014 fitted, the Soundwear played a continuous noise. The noise stopped after that bottom was removed. The profile still names A014 until a replacement pack is chosen ([D-0030](decisions.md#d-0030-core-pack)). The Core cell on this stack was removed. Do not put it back beside the bottom cell ([P-0021](#p-0021-parallel-cells)).

### P-0052 Audio Kit GPIO0

- **Status:** Open
- **Avoid:** Do not hold GPIO0 down while the Audio Kit codec is running. Do not turn on two DIP positions that share GPIO13 or GPIO15.
- **Why:** The kit instruction sheet says GPIO0 is the codec clock, and it is also the boot strap. The V2.2 schematic gives GPIO13 to KEY2, TF DATA3, or JTAG MTCK, and GPIO15 to TF CMD or JTAG MTDO, each by its own ON position. Position 4 is MTCK on GPIO13 ([hardware](hardware.md)).

### P-0053 M144 register sheet

- **Status:** Open
- **Avoid:** Do not code the headphone-insert bit, or the CTIA/OMTP default, from only one sentence of `M144_I2C_protocol.pdf`. Do not rewrite the STM32 I2C address.
- **Why:** The register table and the prose in that sheet state each of those two facts both ways. The address defaults to 0x33 and can be saved into the module's flash. Read the bit on the stack. Leave the address alone ([hardware](hardware.md)).

### P-0054 Core Basic panel

- **Status:** Open
- **Avoid:** Do not init the 2018.03 Core panel with the IPS color correction from M5Stack library v0.2.8. Do not treat that panel as the ILI9342C IPS part named on the current Basic page. Do not use MADCTL `0x68` on it.
- **Why:** The 2019.7 change is TN to IPS, and that library fix exists because the two panels invert each other. This PCB is marked 2018.03, and the picture looks like the TN panel. The SPI pins stay the 2017 sheet ([hardware](hardware.md)). Landscape with the buttons along the bottom is MADCTL `0x08`. `0x68` exchanges rows and columns, so the top row of the 320×240 frame sits on the right. The ILI9341 on the Audio Kit is a different memory ([P-0092](#p-0092-kit-panel)).

### P-0055 Audio Kit codec pins

- **Status:** Open
- **Avoid:** Do not clock GPIO5 as the bit clock on this kit. The profile uses GPIO27 ([D-0017](decisions.md#d-0017-a1s-kit)).
- **Why:** One label wires GPIO23 to SCL, GPIO18 to SDA, and GPIO5 to the bit clock. Those are KEY4, KEY5, and KEY6. The other label uses GPIO32, GPIO33, and GPIO27. On 2026-11-27 this kit answered `0x10` on GPIO33 and GPIO32. With the codec as serial master and the ESP32 driving only MCLK, GPIO27 changed 30654 times and GPIO5 stayed at 1. GPIO25 stayed at 1 in that listen ([hardware](hardware.md)). A press on the wrong guess loads the codec, or the link never starts.

### P-0056 Second framework

- **Status:** Open
- **Avoid:** Do not add ESP-ADF, an ADF pipeline, `arduino-audio-tools`, or the Arduino `ESP32-A2DP` library. Do not paint with M5Unified, M5GFX, LovyanGFX, or LVGL.
- **Why:** The image is C on ESP-IDF v6.1 ([D-0005](decisions.md#d-0005-framework)). ADF is a second framework, and it is not this IDF pin. Its pipelines and default tasks compete with Classic Bluetooth or Wi-Fi on a chip that has no PSRAM ([P-0004](#p-0004-sbc-first), [P-0018](#p-0018-panel-paint)). I2S, the codec, and A2DP stay in this image. The panel is area fills from `ui` ([ui design](ui-design.md#painting)). The Waveshare wiki's Arduino demo is not this driver ([D-0026](decisions.md#d-0026-audio-kit-screen)).

### P-0057 Waveshare logic level

- **Status:** Open
- **Avoid:** Do not power the Waveshare 2.4inch LCD Module from 5 V while it is wired to the Audio Kit.
- **Why:** The module schematic has no level translator. The wiki states that a 5 V supply makes the logic pins 5 V, and a 3.3 V supply makes them 3.3 V. The kit header is 3.3 V ([hardware](hardware.md), [D-0026](decisions.md#d-0026-audio-kit-screen)).

### P-0058 Runner namespace

- **Status:** Open
- **Avoid:** Do not drop the flake on the GitHub runner because bubblewrap failed. Do not apt-install an ESP-IDF tree there. Do not commit `~/.espressif` or the action cache.
- **Why:** Hosted Ubuntu can block unprivileged user namespaces. `idf.py` needs a mount namespace ([P-0041](#p-0041-fhs-namespace)). The workflow clears that restriction for the job, installs Nix, and builds through `nix develop` ([D-0027](decisions.md#d-0027-github-checks)). The toolchain stays in that job's home ([P-0042](#p-0042-install-home)). A green run is not a listening test ([P-0045](#p-0045-build-is-not-a-listening-test)).

### P-0059 Host suite

- **Status:** Open
- **Avoid:** Do not turn `test/` into a second ESP-IDF application, a `firmware/` tree, or another `main/`. Do not apt-install a compiler for it. Do not treat a green host run as a flash or as audio leaving the jack.
- **Why:** The host suite links `logic/` and the font with the compiler already inside the IDF environment, then `test/run` builds `build/core-basic` and `build/audio-kit` ([D-0004](decisions.md#d-0004-one-image), [D-0017](decisions.md#d-0017-a1s-kit), [D-0027](decisions.md#d-0027-github-checks)). Hearing the bridge stays a later test on a board ([P-0045](#p-0045-build-is-not-a-listening-test)).

### P-0060 Panel color buffer

- **Status:** Open
- **Avoid:** Do not write the scratch buffer again until the color transfer has finished. Do not treat `esp_lcd_panel_io_tx_color` as a call that waits.
- **Why:** The SPI driver queues the pixels and returns. On the Core Basic the next fill reused that buffer while the transfer was still reading it. Rules came out dashed and glyphs came out sheared. A short label often finished in time and still looked intact. The panel task waits for `on_color_trans_done` before the next draw.

### P-0061 Visible repaint

- **Status:** Open
- **Avoid:** Do not clear the body and draw it again for a focus move or before the next screen. Do not clear diagnostics on every pass. Do not leave this panel's SPI write clock at 20 MHz.
- **Why:** On the Core2 a per-pixel walk took seconds, so the paint was something you could watch ([P-0018](#p-0018-panel-paint)). Area fills removed that walk. A focus move still cleared the 320×176 body and redrew every card, and the write clock was 20 MHz, so the same procedure was visible on the Core Basic. Home then redrew only the two edges. Menu, devices, settings, and diagnostics still cleared that body first, and diagnostics repeated the clear on every pass. A screen change draws the new rows over the old body and clears the uncovered tail. Diagnostics redraws a heap line only when that number changes. The write clock is 40 MHz.

### P-0062 A1S pin probe

- **Status:** Open
- **Avoid:** Do not put the Audio Kit pin probe in its own ESP-IDF project, `examples/` tree, or `firmware/` tree. Do not enable it from `sdkconfig.defaults`, from a board fragment, or from `test/run`. Do not copy a probe log into a product directory and call that a new pin. Do not flash the probe at a Core Basic that is still on the UART.
- **Why:** The probe is one default-off pass of this image ([D-0029](decisions.md#d-0029-a1s-pin-probe), [P-0044](#p-0044-one-image)). Its build directory is `build/a1s-pin-probe/`, so a product directory stays the product. The 8 MB header also belongs to `build/audio-kit/`. A `result:` line or a `bclk result:` line is a reading. [D-0017](decisions.md#d-0017-a1s-kit) assigned the second label from the record in [hardware](hardware.md). The Waveshare wires stay off the kit for this pass.

### P-0063 Audio Kit word clock

- **Status:** Open
- **Avoid:** Do not treat a still GPIO25 as a missing word clock while both ES8388 ADCs are powered down.
- **Why:** Rev 5.0 register 0 bit LRCM, at its default 0, disables ALRCK while both ADCs are down and disables DLRCK while both DACs are down. The package has one LRCK pin. The 2026-11-27 listen wrote register 8 as `0x80` and counted edges while register 3 was still `0xFC`. GPIO27 toggled and GPIO25 stayed at 1. A later pass cleared register 3 first, and GPIO25 then changed 682 times ([hardware](hardware.md)). The bit clock on this kit stays GPIO27. The word clock is GPIO25.

### P-0064 ASDOUT samples

- **Status:** Open
- **Avoid:** Do not treat exact-zero DMA samples as an ASDOUT reading, and do not clock GPIO5 to obtain them.
- **Why:** A zero sample is a low bit. GPIO35 is input-only and idles low, so a silent or undriven pin fills the buffer with zeros. The 2026-11-27 trials did that on GPIO27 and on GPIO5 and printed `bclk result:` ([hardware](hardware.md)). The bit clock is already GPIO27. The reading is an edge count on GPIO35 while GPIO27 and GPIO25 are running.

### P-0065 ASDOUT level

- **Status:** Open
- **Avoid:** Do not treat a still GPIO35 as a missing ASDOUT pin while the ADC digital volume is at −96 dB, both high-pass filters are on, register 2 is still held, or register 43 still selects separate word clocks.
- **Why:** Registers 16 and 17 default to `0xC0`, −96 dB. Register 15 bit 5 ramps a new value by 0.5 dB per 4 LRCK, so the written `0x00` does not apply until LRCK has run. Register 14 defaults to both high-pass filters on, and a quiet input is then an all-zero code. An all-zero code holds ASDOUT low. The LINPUT1 count of 0 edges on GPIO35 was taken in that state ([hardware](hardware.md)). TRI was clear in the `0x02` readback, and ADCMute was clear in the `0x20` readback. The same count left register 2 at the hold value `0xF3` and left register 43 at its default, so the serial port was still in reset and the ADC word clock was still the separate one. The product image writes 0 dB again after LRCK and the ADC are up, with the ramp off, and writes register 14 as `0x00`. Register 43 is written while register 2 is held, and register 2 is released only after register 3 and register 14 read back ([P-0077](#p-0077-same-lrck), [P-0082](#p-0082-level-retry)). The pin probe follows that release. With the M5GO Bottom removed, the Soundwear link logged `pcm peak 0` for the first 100 frames (`2c:41:a1:21:cf:e5`). A constant code through the default high-pass is that zero, and it holds ASDOUT low. Pulsing register 2 to release the serial port stalls the control bus ([P-0076](#p-0076-adc-digital-reset)).

### P-0066 Headset confirm

- **Status:** Open
- **Avoid:** Do not wait for a second Yes before answering SSP confirm for the sink the listener already activated. Do not leave AVCTP unregistered. Do not treat a headset as a device that types a passcode. Do not keep a failed bond and call the device list a pair.
- **Why:** QC Ultra and QC35 have no digit key. The stack still sends confirm for the selected address. Holding that reply ends the ACL (`0x05` or `0x13`) and the A2DP open fails with status 3. The QC35 then opens PSM 23, decimal, which is AVCTP `0x17`. An image that never initializes AVRCP rejects that PSM. The activated row is the accept. Any other address is still rejected. A legacy PIN and a passkey stay rejected ([P-0025](#p-0025-pairing-needs-the-screen)). Forget and Clear all drop the list entry and the bond.

### P-0067 SBC bitpool

- **Status:** Open
- **Avoid:** Do not advertise an SBC maximum bitpool below 53. Do not drop a channel mode, a subband count, or an allocation method the encoder can use.
- **Why:** With the external codec, a peer set-configuration whose maximum bitpool is above the local cap is rejected (`A2D_NS_MAX_BITPOOL`). The same check rejects a subband count or an allocation method that was left out. The endpoint that must work is bitpool 2–53, both rates, every channel mode, every block length, 4 and 8 subbands, and both allocation methods. The QC35 capture after that wider cap still ended as status 3, then `rcb[0].lidx=3`, then ACL `0x13`. That line is not the bitpool check. The later debug capture showed the truncated discover ([P-0069](#p-0069-discover-window)).

### P-0068 A2DP open reason

- **Status:** Resolved
- **Avoid:** Do not treat `BTA_AV_OPEN_EVT::FAILED status: 3` as the signaling reason.
- **Why:** Status 3 is `BTA_AV_FAIL_STREAM`. The 2026-11-28 debug capture reached `bta_av_open_failed` after `bta_av_co_audio_getconfig` reported `codec_type:2` on `seid:3`, with `num_seps:1`. Codec type 2 is AAC. The headset was already authenticated (`sec_flags:0xbe`, no new confirm). The discover window had kept only that first sink ([P-0069](#p-0069-discover-window)). BTM, L2CAP, SDP, AVDT, the AV application, and BTC are back at warning.

### P-0069 Discover window

- **Status:** Open
- **Avoid:** Do not leave `BT_A2DP_SEP_NUM_MAX` at 1. Do not register AAC to get past that slot.
- **Why:** `AVDT_NUM_SEPS` is that count, and the discover response is cut to it. The QC35 lists an AAC sink first (`seid` 3, codec type 2, SCMS-T `02 02 00`). One slot drops the SBC sink behind it. `bta_av_co_audio_peer_supports_codec` then fails and the open ends as status 3. The window is 3, the top of the Kconfig range. The source registers AAC at 44.1 kHz on seid 0, AAC at 48 kHz on seid 1, and SBC on seid 2 ([P-0086](#p-0086-aac-source)). Those three endpoints fill this window. They do not widen it. The warning-level capture after the window of 3, and before AAC was registered, still ended as status 3 for `2c:41:a1:c7:9f:e1`.

### P-0070 Air bitpool

- **Status:** Open
- **Avoid:** Do not encode at bitpool 53 because the peer allows it. Do not leave the CPU at 160 MHz for this stream. Do not encode a full I2S backlog before the sample clock. Do not pin that encoder above the panel task.
- **Why:** The Soundwear opened (`a2dp up`, address `2c:41:a1:21:cf:e5`) with sink caps bitpool 2–53. The first image encoded at 53 and the tx queue reported overflow 28. The next image logged `sbc air 44100 Hz bitpool 35 of 53` and still hit `l2cab is_cong_cback_context`. The watchdog then found CPU 0 in `BTU_TASK`, and on the next expiry in the `sbc` task inside `EncPacking`. That image was at 160 MHz, and the encoder shared CPU 0 with the Bluetooth task without waiting. The advertised range stays 2–53 ([P-0067](#p-0067-sbc-bitpool)). The frame on the air stays 35 when that value sits inside the peer range. The CPU is 240 MHz. A tick delay cannot pace a 2.9 ms frame while `CONFIG_FREERTOS_HZ` is 100. Putting the encoder on CPU 1 above the panel cleared the watchdog and flashed the panel ([P-0071](#p-0071-tx-queue)). The next image put it back on CPU 0. The I2S read then stopped yielding once the DMA stayed full ([P-0073](#p-0073-idle-yield)).

### P-0071 Tx queue

- **Status:** Open
- **Avoid:** Do not run the SBC encoder above the panel task. Do not call `esp_a2d_source_audio_data_send` again on the next tick when that send was rejected.
- **Why:** The 240 MHz image pinned the encoder to CPU 1 at priority 5. The panel task is on CPU 1 at priority 3. The Soundwear logged `sbc air 44100 Hz bitpool 35 of 53` and about 10 s later only `audio tx queue overflow: 28`, once per 10 ms. That period is one tick of backoff after a rejected send. The panel redraw ran under the encoder, and the screen flashed. That image moved the encoder back to CPU 0. A rejected frame is dropped. If the rejects continue, the stream is suspended and started again, up to three times on one link, so the stack queue is flushed. The histogram redraw was a second flash while the link was up ([P-0072](#p-0072-frame-clock)). The encoder is on CPU 1 again, below the panel ([P-0073](#p-0073-idle-yield)).

### P-0072 Frame clock

- **Status:** Open
- **Avoid:** Do not pace an SBC frame with `esp_timer` while `CONFIG_FREERTOS_HZ` is 100. Do not redraw the home screen from the input meter while audio is running.
- **Why:** The Soundwear stayed up (`sbc air 44100 Hz bitpool 35 of 53`, address `2c:41:a1:21:cf:e5`) and the audio was a steady "si..si" with or without a signal on the line input. The frame is 2.9 ms. The timer wait gives up after 20 ms, which is two ticks, so each short frame was followed by a gap. The headset then stopped the stream (`bta_av_str_stopped`), entered sniff, and dropped the ACL with HCI `0x13`. The same capture flashed the screen for the whole link because the home paint redrew the histogram whenever the meter changed. The encoder discards the DMA backlog once and blocks in the I2S read when that read has to wait. The histogram is not computed and not drawn. A full DMA makes that read return immediately ([P-0073](#p-0073-idle-yield)).

### P-0073 Idle yield

- **Status:** Open
- **Avoid:** Do not keep the SBC encoder on CPU 0 when `i2s_channel_read` returns immediately. Do not yield that path with `vTaskDelay(1)` while `CONFIG_FREERTOS_HZ` is 100.
- **Why:** After the I2S clock, the Soundwear still played strangely (`sbc air 44100 Hz bitpool 35 of 53 blocks 16 sub 8`, address `2c:41:a1:21:cf:e5`). About 21 s later the watchdog named IDLE0. CPU 0 was `BTU_TASK` in `bta_av_proc_stream_evt`, reached from `avdt_scb_chk_snd_pkt` and `bta_av_data_path`. CPU 1 was IDLE1. There was no tx-queue line. The DMA already held the next frame, so the read did not block, the encoder never yielded, and each write confirmation posted the next send. The tick is 1 ms. The encoder runs on CPU 1 at priority 2, below the panel. A one-tick wait on that path is shorter than the frame and fills the tx queue ([P-0074](#p-0074-frame-period)).

### P-0074 Frame period

- **Status:** Open
- **Avoid:** Do not send the next SBC frame before one sample period has elapsed. Do not treat `vTaskDelay(1)` at 1 ms as that period.
- **Why:** The 1 ms image reached `sbc air 44100 Hz bitpool 35 of 53 blocks 16 sub 8` for `2c:41:a1:21:cf:e5`, then `audio tx queue overflow: 28` about 300 ms later. The encoder logged `tx queue full, suspend stream` and the bridge logged `restart a2dp stream` three times. The fourth suspend did not restart, and the link entered sniff. `bta_av_data_path` stops writing once L2CAP already holds its queue limit, and a send from the uncongest callback can leave that packet on the link queue. Frames faster than the sample period reach that limit, and a rejected enqueue does not kick the stack again. The encoder records the start of each frame and does not start the next send until the sample period has elapsed. A blocking I2S read already spends that time. The leftover is a tick delay plus a short spin.

### P-0075 Uncongest send

- **Status:** Open
- **Avoid:** Do not return from the L2CAP uncongest callback while a buffer it queued is still sitting on the link.
- **Why:** With the M5GO Bottom off, the Soundwear at `2c:41:a1:21:cf:e5` opened as master (`role:0`). About 1 s after `sbc air 44100 Hz bitpool 35 of 53` the log filled with `l2cab is_cong_cback_context`. The headset then stopped the stream (`bta_av_str_stopped`), entered sniff, and dropped the ACL with HCI `0x13`. The next link was slave (`role:1`) and stayed up about 83 s, then `audio tx queue overflow: 28` and three suspend/restart cycles, then sniff. `avdt_scb_chk_snd_pkt` sends from inside that callback. `l2c_link_check_send_pkts` appends the buffer and returns while `is_cong_cback_context` is set. The streaming path posts the callback and then serves the link queue with the flag clear ([P-0080](#p-0080-uncongest-defer)). The error line stays for a send that still runs while the flag is set. [P-0079](#p-0079-uncongest-log) had removed the line and is resolved.

### P-0076 ADC digital reset

- **Status:** Open
- **Avoid:** Do not set ES8388 register 2 bit 7 while the control bus is still in use.
- **Why:** The image after `pcm peak 0` wrote register 2 as `0xC5` once the I2S clocks were running, then `0x45` two milliseconds later. The first write returned. The next write hit `I2C hardware timeout detected`. The driver's bus clear logged `GPIO 21 is not usable` and `GPIO 22 is not usable` because those pins were already the I2C bus. The open then failed (`ES8388 arm failed`, `line input is not running`). The Soundwear still reached `sbc air 44100 Hz bitpool 35 of 53` and about 6 s later stopped the stream (`bta_av_str_stopped`, sniff, HCI `0x13`). The open no longer writes `0xC5`. The ADC digital block stays in reset until the clocks run, then register 2 is written with bit 7 clear ([P-0077](#p-0077-same-lrck)). Register 14 is written `0x00` after the clocks ([P-0065](#p-0065-asdout-level)).

### P-0077 Same LRCK

- **Status:** Open
- **Avoid:** Do not leave ES8388 register 43 at its default. Do not release the ADC digital block before MCLK and LRCK are running.
- **Why:** Register 43 defaults to separate ADC and DAC word clocks. The package has one LRCK pin. The recording sequence holds register 2 at `0xF3` while the other registers are written, then writes register 43 as `0x80` and register 2 as `0x55` once the clocks exist. The image that logged `es8388 02=45 03=00 0b=02 0e=00 0f=00 10=00` and `pcm peak 0` had released the digital block in the table, before those clocks, and had never written register 43. `0b=02` is that register's default, and TRI, bit 2, is clear in it. With a source on the microphone jack the first 100 frames were still exact zero, and `audio tx queue overflow: 28` started in the same 300 ms. The table now writes `0xF3`. Register 43 is written before the clocks. The image that then wrote `0x55` and, 20 ms later, the level registers logged `ES8388 arm failed` with no I2C timeout line and closed the codec (`line input is not running`). The level registers are written while the block is still held, the release `0x55` is the last write, and a missed write leaves the clocks running.

### P-0078 Tx queue drop

- **Status:** Open
- **Avoid:** Do not reject an A2DP source frame once the tx queue is past 27. Do not suspend the stream for that reject.
- **Why:** The Soundwear played the microphone jack (`pcm peak` 1812, then 2942, 28709, and 6884, address `2c:41:a1:21:cf:e5`). About 121 s after `sbc air 44100 Hz bitpool 35 of 53` the log filled with `audio tx queue overflow: 28`. The encoder logged `tx queue full, suspend stream` and the bridge logged `restart a2dp stream` three times. The fourth suspend did not restart, and the link entered sniff. `btc_a2dp_source_enqueue_audio_frame` returns without `bta_av_ci_src_data_ready` once the queue is past 27. A write confirm clears congestion and reads one queued frame. While every later frame is rejected, that confirm is not followed by another signal, and the queue stays full. The enqueue path drops the oldest frame, keeps the newest, and still signals data ready. The stream is not suspended for that queue. The suspend log is a send that failed for another reason.

### P-0079 Uncongest log

- **Status:** Resolved
- **Avoid:** Do not silence `l2cab is_cong_cback_context` once the send no longer runs inside that callback.
- **Why:** `idf.py monitor` resets the Core (`rst:0x1 (POWERON_RESET)`). The stored bond is still there (`connect 2c:41:a1:21:cf:e5 bonded 1`). The ACL and A2DP come up as master (`role:0`), then `sbc air 44100 Hz bitpool 35 of 53` and `pcm peak 2897`. About 0.5 s later the log fills with `l2cab is_cong_cback_context`, in a burst and then about twenty lines every second. Each line is the early return after the buffer is already on the link queue. One image removed the line. The frame still stayed on the hold queue, and the headset still played the burst ([P-0080](#p-0080-uncongest-defer)). The callback is posted, so that return is not the streaming path. The error line is restored. A later hit means a send still ran inside the callback ([P-0081](#p-0081-uncongest-post)).

### P-0080 Uncongest defer

- **Status:** Open
- **Avoid:** Do not call the A2DP uncongest callback inside `l2cu_check_channel_congestion`. Do not silence `l2cab is_cong_cback_context`.
- **Why:** On the master link (`role:0`, Soundwear `2c:41:a1:21:cf:e5`) `avdt_scb_chk_snd_pkt` sends from that callback. `l2c_link_check_send_pkts` returns while `is_cong_cback_context` is set, so the frame stays on the hold queue. AVDT still reports the write confirm, and the next frame is pulled. The frames leave together when the controller window opens. The Soundwear sounds worse on that link. After the headset restarts, the Core is slave (`role:1`), that callback is not on the send path, and the sound improves. Silencing the error line does not change the path. The uncongest callback is posted to the Bluetooth task and runs after the L2CAP call returns. A failed post retries ([P-0081](#p-0081-uncongest-post)). The bench has not heard this image on a cold-start master link. The first deferred image, on a slave link (`role:1`), logged `audio tx queue drop 1` about 128 ms after `sbc air` and then one drop every frame. The ACL ended with HCI `0x08`. The callback had been skipped while the hold queue was still above half, so AVDT stayed congested. The callback is delivered in that case as well. A failed post does not mark the channel congested again: that makes `L2CA_DataWrite` free the frame.

### P-0081 Uncongest post

- **Status:** Open
- **Avoid:** Do not run the L2CAP uncongest callback inline when posting it to the Bluetooth task fails. Do not block that task to wait for a free queue slot.
- **Why:** The first posted callback still ran inline when `osi_thread_post` failed. That is the send `l2c_link_check_send_pkts` returns from while `is_cong_cback_context` is set, so the frame stays on the hold queue and leaves in a burst. A failed post leaves the channel marked clear and retries the post from the next send and from a 20 ms alarm. Marking it congested again makes `L2CA_DataWrite` free the frame. The callback runs with the flag clear. Skipping it while the hold queue is still above half leaves AVDT congested, and the tx queue then drops every frame until the supervision timeout ([P-0080](#p-0080-uncongest-defer)). The bench has not heard this image on a cold-start master link.

### P-0082 Level retry

- **Status:** Open
- **Avoid:** Do not release ES8388 register 2 while register 3 still reads `0xFC` or register 14 still reads `0x30`.
- **Why:** After the clocks were up, the write of register 3 as `0x00` returned `ESP_ERR_INVALID_RESPONSE` (`I2C transaction timeout detected`). The following level writes were skipped. The readback was `03=fc 0e=30`, then register 2 was released (`es8388 run 02=55`). `0xFC` is the ADC analog still down. `0x30` is both high-pass filters still on. The first 100 frames logged `pcm peak 1` (`2c:41:a1:21:cf:e5`). The level writes are tried again until register 3 and register 14 read back, and only then is register 2 released.

### P-0083 Replacement pack

- **Status:** Open
- **Avoid:** Do not replace the M5GO Bottom with M5GO Bottom2, M5GO Bottom3, or the Atomic Battery Base. Do not stack Module Battery or Module13.2 Battery onto another cell. Do not treat a middle-module battery as pin-clear while its schematic is absent.
- **Why:** Bottom2 is the Core2 board and Bottom3 is the CoreS3 board. Both still carry lamps, and Bottom2 still carries a microphone. The Atomic Battery Base senses the cell on GPIO33, and GPIO33 is the panel reset on this Core. Module Battery and Module13.2 Battery are described as parallel cells, and their schematics are not in this tree. The packs whose sheets leave GPIO13, GPIO15, and GPIO34 untied to a part are recorded in [hardware](hardware.md). The choice is open ([D-0030](decisions.md#d-0030-core-pack)).

### P-0084 CS tied low

- **Status:** Open
- **Avoid:** Do not treat ILI9341 note 1 as permission to hold CSX at ground on the 4-wire serial interface. Do not close [D-0017](decisions.md#d-0017-a1s-kit) on that note.
- **Why:** The pin table says CSX can be permanently fixed low in MPU interface mode only. Note 1 limits the sentence about no abnormal visible effect to Parallel interface mode. The 4-line serial table shows CSX low during a transfer. The write sequence initializes the serial interface while CSX is high, and a falling edge on CSX starts the transmission ([hardware](hardware.md)). This module is 4-wire SPI. The cable drives CS from GPIO13, the JTAG header pin MTCK ([D-0033](decisions.md#d-0033-audio-kit-dip), [P-0091](#p-0091-audio-kit-dip)). Note 1 is not a reason to move that wire back to ground. The panel driver still requires a CS GPIO. The profile assigns that pin as GPIO13 ([D-0017](decisions.md#d-0017-a1s-kit)).

### P-0085 AAC heap probe

- **Status:** Open
- **Avoid:** Do not register an AAC endpoint from this pass. Do not enable `PORTULA_AAC_HEAP_PROBE` from `sdkconfig.defaults` or from `test/run`. Do not build it into the product directory or into `build/a1s-pin-probe/`. Do not treat an `aac-heap` line as a passed session. Do not give this pass the Audio Kit flash size.
- **Why:** The pass is one default-off open of this image ([D-0031](decisions.md#d-0031-aac-heap-probe), [P-0044](#p-0044-one-image)). Its build directory is `build/aac-heap-probe/`, so the product `sdkconfig` stays the product. It runs on the encoder task after the SBC encoder is open, logs the free heap, the minimum, and the largest block, encodes one silent frame, and closes. The product source registers AAC and SBC ([P-0086](#p-0086-aac-source)). The 2026-11-28 open is recorded in [roadmap](roadmap.md). A generated `sdkconfig` in the product directory wins ([P-0019](#p-0019-leftover-sdkconfig)).

### P-0086 AAC source

- **Status:** Open
- **Avoid:** Do not drop the SBC endpoint. Do not advertise MPEG-2 AAC LC in the source capability. Do not put 44.1 kHz and 48 kHz in the same AAC SEP. Do not advertise any other sample rate. Do not pass the encoder a bitrate below its floor. Do not compare a raw AAC frame with the whole MTU. Do not ignore an encode failure. Do not open the SBC encoder and the AAC encoder for the same stream. Do not treat the Kconfig sentence "only the A2DP sink supports AAC" as the source path being absent. Do not treat this registration as a passed listening session.
- **Why:** The stack walks seid 0 first ([D-0006](decisions.md#d-0006-pcm)). Seid 0 is MPEG-4 AAC LC at 44.1 kHz. Seid 1 is the same codec at 48 kHz. Seid 2 is SBC. A sink that accepts 44.1 kHz AAC is that stream. A sink that accepts AAC only at 48 kHz takes seid 1. Any other sink takes SBC. The stack default config is MPEG-2 AAC LC at 44.1 kHz. A capability mask that includes MPEG-2 keeps that object type, and a sink that lists only MPEG-4 then fails the match. A mask that includes both sample rates keeps 44.1 kHz, so the 48 kHz rate has its own SEP. The air bitrate is at most 128 kbit/s. A configured value under the encoder floor is raised to that floor: 114 kbit/s or 118 kbit/s stereo, 57 kbit/s or 59 kbit/s mono. The send leaves 20 bytes for the LATM header the stack writes. An encode that keeps failing suspends the stream the same way a rejected send does. The task opens the one encoder the config named. `BT_A2DP_CODEC_AAC_ENABLED` turns on the external-codec source path in IDF v6.1; the Kconfig help still says the sink. The 2026-11-28 open showed the encoder fits beside SBC ([roadmap](roadmap.md)). A heard stream is still the session ([P-0004](#p-0004-sbc-first)).

### P-0087 AAC DMA

- **Status:** Open
- **Avoid:** Do not leave the I2S DMA at 6 buffers of 128 frames once AAC is a source codec. Do not throw away samples a short read already copied. Do not put the SBC frame buffers on the AAC encoder stack.
- **Why:** 6×128 frames is 768 samples, about 17 ms at 44.1 kHz. One AAC frame is 1024 samples, about 23 ms, and the encode runs while the DMA keeps filling. The queue is 16 buffers, 2048 samples, about 46 ms at 44.1 kHz. A short read keeps the bytes it copied and fills the tail with silence. The SBC buffers live in their own function, so the AAC call does not hold them on the stack ([P-0086](#p-0086-aac-source)).

### P-0088 Level rail

- **Status:** Open
- **Avoid:** Do not wrap a captured level from the top to the bottom. Do not write the codec or NVS again when the step did not change.
- **Why:** Next on a list wraps, so the previous stop comes around ([D-0007](decisions.md#d-0007-ui)). The level is a gain step. Wrapping it from the top writes the minimum gain at once, and a hold repeats that walk. The step stops at the end. A hold there does not write again.

### P-0089 Sleep current

- **Status:** Open
- **Avoid:** Do not treat the ES8388 power-down row as the board's sleep current. Do not turn 1500 mAh divided by 0.6 mA into a runtime. Do not add a standby row to the phase 1 settings list. Do not wake deep sleep from KEY3 or KEY5.
- **Why:** ES8388 Rev 5.0 section 8.5 lists power-down at 1.9 mW when DVDD, PVDD, and AVDD are 3.3 V. Divided by 3.3 V that is about 0.6 mA at the codec rails. The A1S specification V2.3 lists Deep-Sleep at 5 µA typical, at 3.3 V with the internal regulator. The kit V1.1 table reprints those radio rows and names a 5 V supply. NS4150C lists shutdown current as 1 µA typical and 10 µA maximum at 3.6 V with CTRL low, and this board has two of them. The buck, the charger on the cell, the flash, and the panel are outside those rows. 1500 mAh divided by 0.6 mA is 2500 hours, and that arithmetic assumes the codec is the whole load and the nameplate can be drawn. KEY1 is GPIO36, an RTC GPIO. KEY3 is GPIO19 and KEY5 is GPIO18. The measurement is [D-0022](decisions.md#d-0022-power-and-enclosure). The settings row is [D-0032](decisions.md#d-0032-standby).

### P-0090 Screen CS on MTMS

- **Status:** Resolved
- **Avoid:** Do not seat a TF card while the Waveshare CS wire is on JTAG MTMS. Do not use that header pin as JTAG while the screen CS is on it. Do not hold CS at ground instead ([P-0084](#p-0084-cs-tied-low)).
- **Why:** JTAG MTMS and the TF socket clock are GPIO14. The DIP switch does not lift GPIO14. The 2026-11-30 cable put CS on that pin, so a card in the socket shared the clock with the panel. The 2026-12-01 cable moved CS to JTAG MTCK, GPIO13 ([D-0033](decisions.md#d-0033-audio-kit-dip)). MTMS stays the TF clock. Moving CS back onto it takes the clock the 1-bit card uses ([P-0091](#p-0091-audio-kit-dip)).

### P-0091 Audio Kit DIP

- **Status:** Open
- **Avoid:** Do not turn DIP position 1 or 2 on while CS is on MTCK. Do not turn position 4 off. Do not turn position 3 off while the card is in use. Do not use a 4-bit slot or the SPI card mode. Do not use GPIO12 or GPIO14 as the screen CS. Do not leave the card in the socket at reset.
- **Why:** The product DIP is 00110 from position 1, 0 off and 1 on ([D-0033](decisions.md#d-0033-audio-kit-dip)). Position 4 on connects GPIO13 to the JTAG MTCK pin, which is the screen CS. Position 2 on shorts TF DATA3 to that wire. Position 1 on lets KEY2 ground it. Position 3 on connects GPIO15 to TF CMD. The 1-bit bus is CLK GPIO14, CMD GPIO15, and DATA0 GPIO2. Width 4 and the SPI card mode need DATA3, and that pin is the screen CS. GPIO12 is DATA2. The DIP does not lift it, and GPIO12 high at reset selects 1.8 V flash. A card seated at reset can hold that pin high. GPIO14 is the card clock ([P-0090](#p-0090-screen-cs-on-mtms)). The profile assigns this cable ([D-0017](decisions.md#d-0017-a1s-kit)).

### P-0092 Kit panel

- **Status:** Open
- **Avoid:** Do not init the ILI9341 with the Core MADCTL `0x08`. Do not set MY or MX from a guess. Do not skip the software reset when the reset GPIO is unset.
- **Why:** The glass is 240 by 320. MADCTL `0x08` leaves MV clear, so a column address of 319 is outside that memory. `0x28` is `0x08` with MV set, and the window is 320×240. The BGR bit stays set. A red and blue swap on this glass has not been seen. MY and MX stay clear until a look at the glass. RST is tied to EN. A restart that leaves EN high does not pulse the controller, so the init sends `0x01` and waits 120 ms. The Core TN stays at `0x08` ([P-0054](#p-0054-core-basic-panel), [hardware](hardware.md)).

### P-0093 Audio Kit backlight

- **Status:** Open
- **Avoid:** Do not PWM GPIO21 on the Audio Kit. Do not dim that net with a duty cycle.
- **Why:** GPIO21 is the Waveshare BL pin and both NS4150C CTRL pins. High turns the backlight on and takes the amplifiers out of shutdown. Low turns the backlight off and shuts both amplifiers down. A 5 kHz LEDC duty chops CTRL. The Core backlight stays a PWM. After the dim timeout this image drives the kit pin low ([hardware](hardware.md)).

### P-0094 Sink role

- **Status:** Open
- **Avoid:** Do not initialize the A2DP source and the A2DP sink together. Do not decode in the audio callback. Do not give the AAC decoder an ADTS header. Do not open the SBC decoder and the AAC decoder for one stream. Do not enable the speaker outputs for this mode. Do not clock DOUT while the source mode is up. Do not treat this registration as a heard session.
- **Why:** `BT_A2DP_SEP_NUM_MAX` is 3, and the sink uses the same three endpoints as the source. The external-codec callback receives one raw AAC frame after the stack strips LATM, or SBC frames after the frame-count byte, and the callback frees that buffer. The decoder task is the one that opens a decoder and writes I2S. Register 4 bit 5 is LOUT1 and bit 3 is LOUT2. The Core jack is LOUT2/ROUT2. The kit playback enables LOUT1/ROUT1, which Rev 5.0 names as the headphone pair, and leaves LOUT2/ROUT2 off. GPIO21 high takes the speaker amplifiers out of shutdown ([P-0093](#p-0093-audio-kit-backlight)). Core DOUT is the lamp data pin and is driven only in this mode ([P-0051](#p-0051-audio-and-go-bottom)). A linked decoder is not a passed listening session ([P-0006](#p-0006-external-codec)).

### P-0095 DAC release

- **Status:** Open
- **Avoid:** Do not release ES8388 register 2 with the ADC run value `0x55` on the playback path. Do not set bit 7.
- **Why:** Register 2, from bit 7, is `adc_DigPDN`, `dac_DigPDN`, `adc_stm_rst`, `dac_stm_rst`, `ADCDLL_PDN`, `DACDLL_PDN`, `adcVref_PDN`, `dacVref_PDN`. A 1 powers that block down or holds it in reset. `0x55` is the ADC release: bit 7 is clear, and bits 6, 4, 2, and 0 are set, so the DAC digital block, state machine, DLL, and reference stay down. Playback writes register 4, the mixer, and the volume, then releases register 2 as `0x00` after the clocks. Bit 7 stays clear ([P-0076](#p-0076-adc-digital-reset)). The ADC path still releases `0x55`.

### P-0096 Decoder stack

- **Status:** Open
- **Avoid:** Do not run the sink decoder on the encoder stack of 8192.
- **Why:** The esp_audio_codec note says the task that runs a decoder needs about 20 KB of stack. The sink task is 20480 bytes, on CPU 1 at priority 2. The encoder task stays 8192. A failed `esp_audio_dec_register_default` is not remembered, so the next stream tries the registration again.

### P-0097 AVRCP release

- **Status:** Open
- **Avoid:** Do not send the AVRCP release in the same call as the press. Do not send a press before the peer has connected as a target.
- **Why:** The controller callback reports a connection only when the peer's features include the target role. The press uses one transaction label. The release uses that same label after the press response. A peer that is only a controller does not get a press.
