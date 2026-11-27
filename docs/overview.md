# Overview

Status: baseline · 2026-11-25

Portula is a portable audio bridge on one original ESP32. A listener uses hardware buttons and a screen. There is no touch path on the first boards.

Four jobs define the product, in this order ([D-0002](decisions.md#d-0002-jobs)):

1. **Line to Bluetooth.** Audio from the 3.5 mm input is sent to Bluetooth headphones or speakers as an A2DP source.
2. **Bluetooth to the jack.** A phone is the A2DP source. Portula plays that stream on the 3.5 mm output.
3. **Network to the jack.** An AirPlay or DLNA peer sends one stream. Portula plays it on the 3.5 mm output. This device is the renderer.
4. **Line to the network.** Audio from the 3.5 mm input is sent to an AirPlay or DLNA listener. This device is the sender.

One mode runs at a time. Wi-Fi and Classic Bluetooth stay apart until a measurement says they can share the radio ([D-0004](decisions.md#d-0004-one-image)).

The first boards are the M5 Core Basic stack and the Ai-Thinker ESP32-Audio-Kit V2.2 ([D-0003](decisions.md#d-0003-boards)). The Atom Lite stack is the original mechanical idea and waits until that codec board is built. Phase 1 is the line-to-Bluetooth bridge and the button-and-screen UI on the Core Basic. Phase 2 adds Bluetooth to the jack on that stack. The kit's pin-map test, including the Waveshare panel's pins, and a run of both Bluetooth modes close phase 2. The bench pass that reads the codec label is in [operations](operations.md). See [roadmap](roadmap.md) and [hardware](hardware.md).

Porta and Postern stopped because Spotify's access point refuses the legacy audio key. Portula does not carry that player ([P-0001](pitfalls.md#p-0001-spotify-stays-halted)).

Read [architecture](architecture.md) for the boards, [ui design](ui-design.md) for the controls, and [software](software.md) for the image.
