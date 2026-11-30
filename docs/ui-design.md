# UI design

Status: baseline · 2026-11-25

The first boards have a screen and hardware buttons. They do not have a touch panel. The Atom Lite has one button and one RGB LED and no screen. That grammar is not designed here ([D-0003](decisions.md#d-0003-boards), [D-0007](decisions.md#d-0007-ui)).

The Core Basic layout below was set on 2026-11-24. A scratch note is not a second spec ([D-0015](decisions.md#d-0015-gitignore)). Modes stay in the phase order in [D-0009](decisions.md#d-0009-phases). The 2018.03 panel is the TN panel, 320×240 ([P-0054](pitfalls.md#p-0054-core-basic-panel)). The Audio Kit uses the Waveshare 2.4inch LCD Module, 240×320, rotated to this same 320×240 grid ([D-0026](decisions.md#d-0026-audio-kit-screen)). The cable is in [hardware](hardware.md). The profile assigns that cable ([D-0017](decisions.md#d-0017-a1s-kit)).

## Actions

| Action | Role |
| --- | --- |
| Back | Leave the current capture or screen. On the root screen, with no capture, do nothing visible |
| Next | Move focus to the next stop. The list wraps, so the previous stop is the one that comes around. While a level is captured, step it up and stop at the top. Holding Next repeats that step until the top ([P-0088](pitfalls.md#p-0088-level-rail)) |
| Activate | Run the focused stop. Open, OK, and confirm are this action |

Every input path emits these three. A button does not call the codec, I2S, or the radio ([P-0017](pitfalls.md#p-0017-ui-seam)). `input` translates presses. `ui` owns the stack. A bridge command leaves `ui` only when the focused stop is a bridge control ([software](software.md)).

On the Core Basic face, A is Back, B is Next, and C is Activate. A is GPIO39, B is GPIO38, and C is GPIO37.

The Audio Kit uses the same three roles: KEY1 is Back, KEY3 is Next, and KEY5 is Activate ([D-0020](decisions.md#d-0020-button-map)). KEY1 is GPIO36, KEY3 is GPIO19, and KEY5 is GPIO18. The profile assigns those three ([D-0017](decisions.md#d-0017-a1s-kit)). Do not copy the Core2 wheel, the touch thirds, or the HMI side keys onto these boards ([P-0011](pitfalls.md#p-0011-foreign-pins)).

A press runs on release. While a level is captured, holding Next repeats the step. That hold stays on the level. It is not Back, and it is not a private shortcut to another screen ([P-0016](pitfalls.md#p-0016-one-navigation-model)).

When the backlight is dim, the first press of any key only restores it. That press is not an action.

The soft-key bar shows one mark over each key. The marks do not change with the screen.

| Key | Mark | Action |
| --- | --- | --- |
| A, left | Triangle pointing left | Back |
| B, middle | Triangle pointing down | Next |
| C, right | Circle | Activate |

## Palette

The palette is decided ([D-0021](decisions.md#d-0021-palette)). These are the specified colors on the TN panel.

| Token | Hex | Use |
| --- | --- | --- |
| Background | `#121417` | Screen ground |
| Surface | `#1E2229` | Cards and inactive rows |
| Divider | `#2E3440` | One-pixel rules between zones and soft keys |
| Primary text | `#F2F4F8` | Titles, names, short-press labels |
| Secondary text | `#8E97A4` | Second line of a card, long-press label |
| Line to Bluetooth | `#00C2CB` | Phase 1 accent |
| Bluetooth to the jack | `#2F80ED` | Phase 2 accent |
| Network to the jack | `#27AE60` | Phase 3 accent |
| Line to the network | `#F2994A` | Phase 4 accent |
| Warning | `#EB5757` | Clip, a jack the snapshot reports as absent, the lowest battery step |

The mode pill, the flow arrow, and the focused row use the accent of the mode on screen.

## Layout

The Core Basic panel is three zones.

| Zone | Rows | Height | Contents |
| --- | --- | --- | --- |
| Status | 0–27 | 28 px | Mode pill on the left. Jack and radio marks when the snapshot has them. Battery icon on the right |
| Body | 28–203 | 176 px | Flow banner, peer card, meter, level bar. Browsing focus stops on the banner, the card, and the level |
| Soft keys | 204–239 | 36 px | Three columns over A, B, and C. A left triangle, a down triangle, and a circle |

Inside the body, the banner sits high, then the card, then the meter, then the level bar. One stop is focused. The focused stop is what Activate runs.

The mode pill is a short name: `Line BT`, `BT Jack`, `Net Jack`, or `Line Net`. The banner spells the same mode out: the source, an arrow, the destination, then the codec, the rate, and the link. Legal rates are 44.1 kHz and 48 kHz. Bluetooth sessions name AAC or SBC, whichever stream is up ([D-0006](decisions.md#d-0006-pcm)).

The battery icon is four segments. It shows the charger reading. It does not show a percentage. The lowest step uses the warning color.

## Home

Home is the root screen.

Browsing focus moves through the flow banner, the peer card, and the level bar. Activate on the banner opens the menu. Activate on the card opens Devices. Activate on the level captures it. Back from that capture returns to browsing and leaves the screen where it is ([use cases](use-cases.md#uc-03-leave-a-screen)).

Phase 1 is line to Bluetooth. The banner reads the jack toward Bluetooth. The card names the sink, or that no sink is connected. The level is input gain. While it is captured, its frame is two solid pixels, Next steps it up and stops at the top, and holding Next repeats that step until the top ([P-0088](pitfalls.md#p-0088-level-rail)). Activate mutes. Mute is a bridge command. The step size is whatever the codec driver exposes. The screen does not invent a decibel table. A clip mark uses the warning color when the snapshot says the input peaked. The link line is what says whether audio is up ([UC-04](use-cases.md#uc-04-see-that-nothing-is-playing)).

Phase 2 uses this home for Bluetooth to the jack. The banner reads Bluetooth toward the jack. The card names the phone, or that no phone is connected. The level is output volume for that mode. Activate on the captured level is play/pause.

A jack mark is drawn only from the snapshot. Phase 1 cares about the input jack. Phase 2 cares about the output jack. The STM32 insert bit is not coded from the disputed sheet ([P-0053](pitfalls.md#p-0053-m144-register-sheet)). An absent jack is not described as a link.

## Menu

The menu lists line to Bluetooth, Bluetooth to the jack, then Settings. Later phases add their mode row in that phase ([P-0015](pitfalls.md#p-0015-phase-creep)). The active mode is marked with its accent.

Activate on a mode row selects it. Starting a mode stops the mode that was running ([requirements](requirements.md)). Bluetooth and Wi-Fi are not up together ([P-0002](pitfalls.md#p-0002-one-radio)). The menu names that change. The handoff is a stop, then a start ([software](software.md)).

## Devices

Devices is the picker ([UC-02](use-cases.md#uc-02-pair-headphones)). Rows are sinks the bridge remembers and sinks the inquiry has found. A search row is in the list. Activate connects a focused sink, or disconnects the connected one. The first answering device is not the connection ([P-0025](pitfalls.md#p-0025-pairing-needs-the-screen)). A signal figure is shown when the inquiry has one. The list is drawn again when the peer generation in the snapshot changes, including a name that arrives after inquiry. Back returns to Home.

When the list has a sink, two more rows follow it. Forget removes the sink that was focused last. Clear all removes every remembered sink. Both drop the stored last sink when it is one of those addresses, and both drop the bond when the radio is up. A failed pair stays in the list until one of these rows runs.

## Pairing

The listener activates one row. That row is the accept. The stack may still ask for SSP confirm, including for a headset that has no digit key. The image answers yes for that address and does not paint a code to type. A confirm for a different address is rejected. A legacy PIN and a passkey entry are rejected without a screen ([P-0066](pitfalls.md#p-0066-headset-confirm)).

## Settings

Phase 1 has two entries.

| Entry | Behavior |
| --- | --- |
| Backlight | Activate cycles 30 seconds, 60 seconds, and always on. An unset value is 60 seconds |
| Diagnostics | Opens the readings: free heap, minimum free heap, largest free block, and the firmware version |

The chosen timeout is restored with the rest of the small state ([software](software.md)). After the timeout the backlight dims. Always on does not dim. The dim duty is not a measured current ([D-0022](decisions.md#d-0022-power-and-enclosure)).

A standby row is open ([D-0032](decisions.md#d-0032-standby)). It is not a phase 1 entry. The three actions stay the only navigation ([P-0016](pitfalls.md#p-0016-one-navigation-model)).

Phase 3 adds credential entry on this list. Wi-Fi is up only in a Wi-Fi mode ([P-0002](pitfalls.md#p-0002-one-radio)). The protocol stays [D-0025](decisions.md#d-0025-network-renderer).

Jack standard and lamp brightness are not entries. The CTIA/OMTP default is unread ([P-0053](pitfalls.md#p-0053-m144-register-sheet)). The bottom-board lamps share the codec data pins ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)).

## Later phases

A track title goes in the short label when the stack has one. Phase 3 uses the same receive shape: the card carries the address and the protocol once [D-0025](decisions.md#d-0025-network-renderer) chooses it. Phase 4 uses the phase 1 shape, with the listener on the card. The session on the card is 16-bit stereo PCM at 44.1 kHz or 48 kHz ([D-0006](decisions.md#d-0006-pcm), [P-0050](pitfalls.md#p-0050-renderer-before-sender)).

The same three actions cover those screens. Elaboration is density and feedback on this grid ([P-0016](pitfalls.md#p-0016-one-navigation-model)).

## Painting

Static ground, rules, and labels are drawn as areas when the screen changes. A focus move redraws the two edges, not the body. A screen change draws the new rows over the old body and clears the uncovered tail. A later tick repaints the box that changed: battery, link, label, meter, level, or soft keys ([P-0061](pitfalls.md#p-0061-visible-repaint)). There is no 320×240 framebuffer ([P-0018](pitfalls.md#p-0018-panel-paint)).

One scratch buffer, at most 8 KB, is reused for the meter, for a label that does not fit the card, and for the level bar. Fonts and icon shapes live in flash. Icons are lines and fills. Names and titles are fixed buffers of 48 bytes. The panel path does not allocate strings as it paints.

The panel task is not the encoder task and not a per-pixel walk on the main task ([P-0018](pitfalls.md#p-0018-panel-paint)). The image does not take ESP-ADF, LVGL, or an Arduino graphics library for this ([P-0056](pitfalls.md#p-0056-second-framework)).

Meter bins, the clip flag, the level step, jack presence, and the battery step arrive in the snapshot. The snapshot has no PCM ([D-0008](decisions.md#d-0008-seam)).

## Lamps

Module lamps and the Atom Lite RGB stay off. The ten lamps on the M5GO Bottom stay off. Their data pin is the codec data out on this stack ([P-0051](pitfalls.md#p-0051-audio-and-go-bottom)). A replacement pack is open ([D-0030](decisions.md#d-0030-core-pack)).

## Atom Lite

When that board exists, it maps the same three actions onto one button and the LED. It does not grow a private menu model, and it does not use this 320×240 grid.
