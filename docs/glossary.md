# Glossary

Status: baseline · 2026-11-23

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
| Core Basic stack | M5 Core Basic, dated by the project as 2018.3, plus M5 Audio and the M5 GO Bottom. |
| A1S kit | An ESP32-A1S module development kit, plus a small I2C or SPI screen whose model is not chosen. |
| Atom Lite stack | M5 Atom Lite, a codec board, and the M5 Atomic Battery Base. Not the first hardware. |
| Action | Previous, Next, Activate, or Back. Buttons and the screen emit these ([D-0007](decisions.md#d-0007-ui)). |
| Snapshot | The status the bridge publishes for the screen: mode, link, and a short label. It does not carry PCM. |
| SBC | The A2DP codec that has to work. |
| AAC | A later A2DP codec. A linked encoder is not a passed session. |
