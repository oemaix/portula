# Use cases

Status: baseline · 2026-11-24

The listener is one person with the device, a 3.5 mm source or a pair of headphones. The phone is a Bluetooth peer in phase 2. In phase 3 a network peer sends one stream. In phase 4 a network receiver plays the jack. The phone is not a Portula application.

## Phase 1

### UC-01 Hear the jack on headphones

The 3.5 mm input is plugged into a source. The listener starts the line-to-Bluetooth mode. Headphones that are already paired play that audio. The screen shows the mode and that the link is up.

### UC-02 Pair headphones

The listener opens the device list, waits for a discovery result, and activates one row. Portula connects to that row. It does not bond the first rendering device that answers ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen)).

### UC-03 Leave a screen

Back returns to the previous screen. On the home screen, Back leaves a captured level and stays on that screen. With no capture, Back does nothing visible.

### UC-04 See that nothing is playing

The bridge is idle or the headphones are gone. The screen says so. The jack is not described as a successful link.

## Phase 2

### UC-05 Hear a phone on the jack

The listener selects the Bluetooth-to-jack mode. The phone connects as an A2DP source. The 3.5 mm output plays that stream. Line-to-Bluetooth is not running in the same session ([D-0004](decisions.md#d-0004-one-image)).

## Phase 3

### UC-06 Hear the network on the jack

The listener selects the network-to-jack mode. One peer sends a stream, and the 3.5 mm output plays it. The protocol is still open ([D-0025](decisions.md#d-0025-network-renderer)). Bluetooth is not up in this mode. Line-to-Bluetooth and Bluetooth-to-jack are not running in the same session ([D-0004](decisions.md#d-0004-one-image)).

## Phase 4

### UC-08 Send the jack onto the network

The listener selects the line-to-network mode. A receiver that speaks the chosen protocol plays the 3.5 mm input. The protocol is still open ([D-0019](decisions.md#d-0019-network-sender)). Bluetooth is not up in this mode. The renderer is not running in the same session.

## Any phase

### UC-07 Move and confirm

Next moves the focus to the next stop and wraps, so the previous stop comes around. While a level is captured, Next steps that level up and stops at the top, and holding Next repeats the step until the top ([P-0088](pitfalls.md#p-0088-level-rail)). Activate runs the focused stop. Back leaves the screen or the capture. These three actions cover every screen ([D-0007](decisions.md#d-0007-ui), [ui design](ui-design.md#actions)).
