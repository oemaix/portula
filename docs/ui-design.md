# UI design

Status: baseline · 2026-11-23

The first boards have a screen and hardware buttons. They do not have a touch panel. The Atom Lite has one button and one RGB LED and no screen. That grammar is not designed here ([D-0003](decisions.md#d-0003-boards), [D-0007](decisions.md#d-0007-ui)).

## Actions

| Action | Role |
| --- | --- |
| Previous | Move focus to the previous row |
| Next | Move focus to the next row |
| Activate | Run the focused row |
| Back | Pop the screen. On the root screen, do nothing visible |

Every input path emits these four. A button does not call the codec, I2S, or the radio ([P-0017](pitfalls.md#p-0017-ui-seam)). Which physical key is which action is open ([D-0020](decisions.md#d-0020-button-map)). Until that decision, a key with no fixed role does what the label on the screen says.

The Core Basic face has three buttons. Four actions on three keys need a long press or a label, and that choice is the open decision. The A1S kit's keys are not identified. Do not copy the Core2 wheel, the touch thirds, or the HMI side keys onto these boards ([P-0011](pitfalls.md#p-0011-foreign-pins)).

## Visual language

Screens are a short stack of flat blocks: a title, one focused block, and a few rows. Type is large. One block is focused. The focused block is what Activate runs.

The look is not a phone skin and not a desktop port. The palette is not decided ([D-0021](decisions.md#d-0021-palette)).

## Phase 1 screens

| Screen | Purpose |
| --- | --- |
| Status | The mode name, the link, and the way into Devices and Settings |
| Devices | Discovery rows. Activate connects. The list is the picker ([UC-02](use-cases.md#uc-02-pair-headphones)) |
| Settings | Entries that exist in phase 1 only |

`ui` owns the stack. `input` translates buttons into the four actions. Widgets do not read I2C. A bridge command leaves `ui` only when the focused block is a bridge control ([software](software.md)).

## Later phases

Phase 2 adds the Bluetooth-to-jack mode as another row on Status, using the same actions. Phase 3 adds the network-to-jack mode the same way. Phase 4 adds the line-to-network mode the same way. Elaboration is density and feedback, not a new navigation model ([P-0016](pitfalls.md#p-0016-one-navigation-model)).

The Atom Lite, when its board exists, maps the same four actions onto one button and the LED. It does not grow a private menu model on that day.

## Lamps

No LED meaning is assigned. Leave module lamps and the Atom Lite RGB off until a decision gives them a job. Do not copy Porta's source colors onto a lamp that this product has not named.
