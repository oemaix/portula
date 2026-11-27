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
- **Why:** An ESP32 without PSRAM can run out of RAM with an AAC encoder plus A2DP. The 2017 Core sheet has no PSRAM. The Atom Lite page lists none. The Audio Kit datasheet V1.1 states 64 Mbit of PSRAM, and that figure is not a measurement of free heap. SBC is the session that has to pass ([D-0006](decisions.md#d-0006-pcm)). Record the free heap after the Bluetooth stack is up, on that board, before AAC is called done.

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
- **Avoid:** Do not implement phase 2, phase 3, or phase 4 work in phase 1. Do not implement phase 3 or phase 4 work in phase 2. Do not implement phase 4 work in phase 3. Do not open the Audio Kit codec or panel profile before the end of phase 2. Do not start the Atom Lite drivers while that board is unbuilt.
- **Why:** [D-0009](decisions.md#d-0009-phases). Landing a later phase early freezes a guess. I2C, the bit clock, the word clock, and the Waveshare cable for this kit are recorded. The profile stays unassigned until a data pin goes high, the panel driver accepts CS held at ground, and a run of line-to-Bluetooth and Bluetooth-to-the-jack are in the same change ([D-0003](decisions.md#d-0003-boards), [D-0017](decisions.md#d-0017-a1s-kit), [D-0026](decisions.md#d-0026-audio-kit-screen)). The bench pass does not assign the profile ([D-0029](decisions.md#d-0029-a1s-pin-probe)).

### P-0016 One navigation model

- **Status:** Open
- **Avoid:** Do not add touch or a per-screen shortcut that bypasses Previous, Next, Activate, and Back.
- **Why:** [D-0007](decisions.md#d-0007-ui). A second model drifts the moment a screen is added. A long press may later be how three keys cover four actions, and that binding is [D-0020](decisions.md#d-0020-button-map), not a private shortcut.

### P-0017 UI seam

- **Status:** Open
- **Avoid:** Do not call the codec, I2S, Bluetooth, or Wi-Fi from `input` or `ui`. Do not put PCM in the snapshot.
- **Why:** [D-0008](decisions.md#d-0008-seam). The image is one ESP-IDF application. A widget toolkit or a second process spends the RAM the session needs and gives the screen another way to reach the codec.

### P-0018 Panel paint

- **Status:** Open
- **Avoid:** Do not paint a 320×240 frame from the main task. Do not decide the color of every pixel in a loop on that task. Do not leave `CONFIG_ESP_MAIN_TASK_STACK_SIZE` at 3584 once a panel is brought up.
- **Why:** On the Core2 the first paint overflowed 3584 bytes and the chip reboot-looped (`A stack overflow in task main`). A per-pixel walk took seconds and blocked input. Blocks are filled as areas. This ESP32's LCD SPI cannot DMA from PSRAM. `sdkconfig.defaults` sets 16384 so the first panel change does not repeat that overflow. Re-measure on the Core Basic panel, which is 320×240 SPI. The Audio Kit panel is the Waveshare module ([D-0026](decisions.md#d-0026-audio-kit-screen)). The measurement for that profile waits until [D-0017](decisions.md#d-0017-a1s-kit) assigns its pins. Do not copy the Core2 GPIO map with the stack size.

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
- **Why:** Each charger has its own cell. Paralleling them cooks a cell. One pack has to be named before a case is closed.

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
- **Why:** The V2.2 schematic and the V1.1 datasheet are in `docs/3rd-party/` and they are this board. Figure 7 of the module specification is a blurred schematic and it labels the bit clock and the I2C pair twice ([hardware](hardware.md)). Both labels stay written down. A test on this module picks one. A profile that is unset does not open a bus ([D-0017](decisions.md#d-0017-a1s-kit)).

### P-0025 Pairing needs the screen

- **Status:** Open
- **Avoid:** Do not connect to the first discoverable rendering device. Do not answer pairing with PIN `1234` or with SSP Just Works and call that the product.
- **Why:** Postern did that because the Stamp Pico has no display. The first Portula boards have a screen. The listener activates a row ([UC-02](use-cases.md#uc-02-pair-headphones)). The Atom Lite has no screen. Its pairing stays inside the same four actions when that board is in scope, and it is not designed by copying the open PIN.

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
- **Why:** A014 ties an infrared LED to GPIO13, SK6812 data to GPIO15, and a MAX4466 output to GPIO34 through 0 Ω. With M144 on side A those are SCLK, DOUT, and DIN ([D-0016](decisions.md#d-0016-core-basic-map), [hardware](hardware.md)). The microphone amplifier drives the wire. The Core cell on this stack was removed. Do not put it back beside the bottom cell ([P-0021](#p-0021-parallel-cells)).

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
- **Why:** The 2019.7 change is TN to IPS, and that library fix exists because the two panels invert each other. This PCB is marked 2018.03, and the picture looks like the TN panel. The SPI pins stay the 2017 sheet ([hardware](hardware.md)). Landscape with the buttons along the bottom is MADCTL `0x08`. `0x68` exchanges rows and columns, so the top row of the 320×240 frame sits on the right.

### P-0055 Audio Kit codec pins

- **Status:** Open
- **Avoid:** Do not put the Audio Kit codec pins into the profile before [D-0017](decisions.md#d-0017-a1s-kit) closes. Do not clock GPIO5 as the bit clock on this kit.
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
- **Why:** The host suite links `logic/` and the font with the compiler already inside the IDF environment, then `test/run` builds the one image ([D-0004](decisions.md#d-0004-one-image), [D-0027](decisions.md#d-0027-github-checks)). Hearing the bridge stays a later test on a board ([P-0045](#p-0045-build-is-not-a-listening-test)).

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
- **Avoid:** Do not put the Audio Kit pin probe in its own ESP-IDF project, `examples/` tree, or `firmware/` tree. Do not enable it from `sdkconfig.defaults` or from `test/run`. Do not copy either Figure 7 label into the Audio Kit profile because the probe logged it. Do not flash the probe at a Core Basic that is still on the UART.
- **Why:** The probe is one default-off pass of this image ([D-0029](decisions.md#d-0029-a1s-pin-probe), [P-0044](#p-0044-one-image)). Its build directory is `build/a1s-pin-probe/`, so the product `sdkconfig` stays the product. The 8 MB header belongs to that directory. A `result:` line or a `bclk result:` line is a reading. [D-0017](decisions.md#d-0017-a1s-kit) closes when that reading is written into [hardware](hardware.md) and the profile is assigned in the same change. The Waveshare wires stay off the kit for this pass.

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
- **Avoid:** Do not treat a still GPIO35 as a missing ASDOUT pin while the ADC digital volume is at −96 dB or both high-pass filters are on.
- **Why:** Registers 16 and 17 default to `0xC0`, −96 dB. Register 15 bit 5 ramps a new value by 0.5 dB per 4 LRCK, so the written `0x00` does not apply until LRCK has run. Register 14 defaults to both high-pass filters on, and a quiet input is then an all-zero code. An all-zero code holds ASDOUT low. The LINPUT1 count of 0 edges on GPIO35 was taken in that state ([hardware](hardware.md)). TRI was clear in the `0x02` readback, and ADCMute was clear in the `0x20` readback.
