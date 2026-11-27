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

From this shell, in the repository root:

```sh
idf.py set-target esp32
idf.py build
```

`idf.py` enters its install through bubblewrap and needs a mount namespace ([P-0041](pitfalls.md#p-0041-fhs-namespace)). Flash with `idf.py -p` and the port chosen at that moment. This page does not name a port, a baud rate, or an offset. The container bind-mounts every host `ttyUSB*` and `ttyACM*` node onto `/dev` while it runs ([P-0040](pitfalls.md#p-0040-serial-device-node)).

Delete a generated `sdkconfig` after changing `sdkconfig.defaults`. The generated file is gitignored and it wins ([P-0019](pitfalls.md#p-0019-leftover-sdkconfig)).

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
