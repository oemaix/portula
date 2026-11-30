# Vision and scope

Status: baseline · 2026-11-25

## Vision

Portula should feel like one small bridge, not like a development kit and not like a music service. The listener picks a mode, sees whether the link is up, and gets out with one action. The four jobs are modes of that same object.

## In scope

- The four jobs in [D-0002](decisions.md#d-0002-jobs), in the phases in [D-0009](decisions.md#d-0009-phases).
- The Core Basic stack and the ESP32-Audio-Kit V2.2 first. The Atom Lite stack after its codec board exists ([D-0003](decisions.md#d-0003-boards)).
- One button-and-screen action set, large enough that a later screen does not invent a second model ([D-0007](decisions.md#d-0007-ui)).
- One ESP-IDF image. The panel and the bridge meet at commands and a status snapshot ([D-0008](decisions.md#d-0008-seam)).
- A Nix development shell, and an optional Ubuntu 26.04 devcontainer ([D-0005](decisions.md#d-0005-framework), [D-0011](decisions.md#d-0011-devcontainer)).

## Out of scope

- Spotify, librespot, cspot, the Web Playback SDK, and the partner embedded SDK ([P-0001](pitfalls.md#p-0001-spotify-stays-halted)).
- AirPlay 2 in either direction, until a decision names it ([P-0050](pitfalls.md#p-0050-renderer-before-sender)).
- A phone or desktop app as a Portula product surface.
- A local music library, voice assistants, equalizers, and multi-room groups.
- A second radio board. Porta split Wi-Fi and A2DP across two modules because those jobs ran together. These jobs are modes ([D-0004](decisions.md#d-0004-one-image)).
- Touch on the first two boards. The Atom Lite has no screen; its one-button grammar is later, and it uses the same actions.
- A separate enclosure, radio approval, and safety approval ([D-0022](decisions.md#d-0022-power-and-enclosure)). The license is Apache 2.0 ([D-0010](decisions.md#d-0010-license)).

## Phases

Phase 1 is line in to A2DP on the Core Basic, with enough UI to pair and to show the link. The Audio Kit profile runs that same path. Phase 2 is A2DP to the jack on the Core, and its last step is a run of both Bluetooth modes on the kit. Phase 3 is the AirPlay or DLNA renderer on the jack. Phase 4 is the line sender. Later work does not land in an earlier phase ([P-0015](pitfalls.md#p-0015-phase-creep)).

## This phase

The image is C on ESP-IDF v6.1 at the repository root ([D-0005](decisions.md#d-0005-framework)). Phase 1 and phase 2 are in the tree for the Core Basic profile and for the Audio Kit profile. The sink and the source are different modes. The image does not start Wi-Fi.
