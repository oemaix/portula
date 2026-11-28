# Glossary

Status: baseline · 2026-11-25

| Term | Meaning |
| --- | --- |
| Portula | This product and this image. |
| Porta | The halted Core2 player. It is not a module of this tree. |
| Postern | The halted Stamp Pico A2DP image. It is not a submodule of this tree. |
| Mode | One of the four jobs, running alone. |
| Line to Bluetooth | 3.5 mm input to an A2DP source session. Phase 1. |
| Bluetooth to the jack | An A2DP sink session played on the 3.5 mm output. Phase 2. |
| Network to the jack | One AirPlay or DLNA stream played on the 3.5 mm output. Phase 3. Portula is the renderer. |
| Line to the network | 3.5 mm input sent to an AirPlay or DLNA listener. Phase 4. Portula is the sender. |
| Renderer | The phase 3 role. Portula accepts one stream and plays it on the jack. A DLNA renderer plays a URL a control point names. |
| Sender | The phase 4 role. Portula sends the line input to one AirPlay or DLNA listener. This is not a library of files. |
| Board profile | The compile-time choice of Core Basic, A1S, or Atom Lite ([D-0004](decisions.md#d-0004-one-image)). |
| Core Basic stack | M5 Core Basic PCB 2018.03, plus Module Audio (M144) and the M5GO Bottom (A014). The panel is the TN panel from before 2019.7. Replacing that bottom is open ([D-0030](decisions.md#d-0030-core-pack)). |
| A1S kit | Ai-Thinker ESP32-Audio-Kit V2.2. The module is an ESP32-A1S with an ES8388. The screen is the Waveshare 2.4inch LCD Module, an ILI9341 ([D-0026](decisions.md#d-0026-audio-kit-screen)). |
| Atom Lite stack | M5 Atom Lite, a codec board, and the M5 Atomic Battery Base. Not the first hardware. |
| Action | Back, Next, or Activate. The left mark is Back, the down mark is Next, and the circle is Activate ([D-0007](decisions.md#d-0007-ui)). |
| Snapshot | The status the bridge publishes for the screen: mode, link, a short label, and the small home-screen readings. It does not carry PCM. |
| SBC | The A2DP codec that has to work. |
| AAC | The A2DP source codec when the sink accepts MPEG-4 AAC LC at 44.1 kHz or 48 kHz. SBC is the other stream. A linked encoder is not a passed session. |
