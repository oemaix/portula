# Portula

Small ESP32 audio bridge. Line in to Bluetooth, then Bluetooth to the 3.5 mm jack, then AirPlay or DLNA. No Spotify path.

A 3.5 mm jack and Bluetooth change places. A later phase plays a network stream on the jack, and the phase after that sends the jack out over the local network.

The name sits in the same series as the other two. Porta is the gate. Postern is the small side gate. Portula is the little gate.

Porta and Postern are halted. Porta reaches Spotify login and the track name, then the access point refuses the legacy audio key, so the jack stays silent. Postern, the Stamp Pico image, is unused until a project needs it again. Portula does not resume either tree. The jobs and the order are in [docs/roadmap.md](docs/roadmap.md).

**Status:** Phase 1 and phase 2 are in the tree for the Core Basic profile and the Audio Kit profile. Phase 1 is line in to Bluetooth. Phase 2 is Bluetooth to the jack, with AAC at 44.1 kHz, AAC at 48 kHz, and SBC. Atom Lite leaves its buses closed. No board has been flashed from this tree. A build is not a listening test.

## Jobs

In this order:

1. **Line to Bluetooth.** Audio from the 3.5 mm input is sent to Bluetooth headphones or speakers.
2. **Bluetooth to the jack.** Audio from a phone, as an A2DP source, plays on the 3.5 mm output.
3. **Network to the jack.** One AirPlay or DLNA stream plays on the 3.5 mm output. Portula is the renderer.
4. **Line to the network.** Audio from the 3.5 mm input is sent to an AirPlay or DLNA listener. Portula is the sender.

The first two hardware targets are an M5 Core Basic stack and an Ai-Thinker ESP32-Audio-Kit V2.2 with a Waveshare 2.4inch LCD Module. The M5 Atom Lite stack waits until its codec board exists. See [docs/architecture.md](docs/architecture.md) and [docs/hardware.md](docs/hardware.md).

## Documentation

| Document | Contents |
| --- | --- |
| [Overview](docs/overview.md) | What the product is |
| [Vision and scope](docs/vision-and-scope.md) | Aims, boundaries, phases |
| [Glossary](docs/glossary.md) | Terms used in the suite |
| [Use cases](docs/use-cases.md) | What a listener can do |
| [Requirements](docs/requirements.md) | Functional and non-functional requirements |
| [UI design](docs/ui-design.md) | Buttons, screens, visual rules |
| [Architecture](docs/architecture.md) | Boards, modes, radios |
| [Hardware](docs/hardware.md) | The three targets, what the vendor sheets say, and what is still open |
| [Software](docs/software.md) | The image and the seams |
| [Operations](docs/operations.md) | Devshell, container, editor, agent hook |
| [Roadmap](docs/roadmap.md) | Phases and current status |
| [Decisions](docs/decisions.md) | Decided and undecided items (`D-xxxx`) |
| [Pitfalls](docs/pitfalls.md) | Traps to avoid (`P-xxxx`) |

The notes under `tmp/design-notes/` are local scratch from 2026-11-01. They are not part of this specification.

## Development

The supported entry is the Nix flake:

```sh
nix develop
```

From that shell, in this directory. Each board has its own build directory. The commands are in [docs/operations.md](docs/operations.md).

```sh
idf.py -B build/core-basic \
    -DSDKCONFIG=build/core-basic/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/core-basic/sdkconfig.defaults" \
    build
```

The default terminal profile **Nix Develop** runs the same shell. The container is optional. Details are in [docs/operations.md](docs/operations.md).

## Layout

```text
README.md
LICENSE                     Apache 2.0
CONTRIBUTING.md             how to change the tree
SECURITY.md                 how to report a vulnerability
.github/workflows/test.yml  host suite, then the image build
logic/                      decisions shared by the image and the host suite
test/                       host suite (`test/run`)
CMakeLists.txt              ESP-IDF project entry
sdkconfig.defaults          shared ESP32 target, Bluetooth, the large app partition
boards/                     one defaults fragment per product board
main/                       profile, NVS init, start of one mode
input/                      face buttons to Back, Next, and Activate
ui/                         panel and the screen stack
bridge/                     codec, I2S, A2DP source
docs/                       specification
docs/3rd-party/             vendor datasheets and schematics (not tracked)
flake.nix                   development shell
.devcontainer/              optional Ubuntu 26.04 session on the host Nix
.vscode/                    local editor profile (not tracked)
.cursor/                    local Cursor rules and hook (not tracked)
tmp/                        local design scratch (not tracked)
```

The license is Apache 2.0 (`LICENSE`). Changes follow [CONTRIBUTING.md](CONTRIBUTING.md). A vulnerability is reported through [SECURITY.md](SECURITY.md).
