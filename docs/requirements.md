# Requirements

Status: baseline · 2026-11-23

## Functional

| Id | Requirement |
| --- | --- |
| FR-01 | Phase 1 sends 3.5 mm input audio to one paired A2DP sink. |
| FR-02 | Phase 1 can discover sinks and connect to the one the listener activates. |
| FR-03 | The screen shows the mode and whether the link is up. |
| FR-04 | Back, Next, and Activate are the only navigation actions. Next wraps. |
| FR-05 | Phase 1 is finishable with the buttons and the screen. No host tool is required to pair. |
| FR-06 | Phase 2 plays one A2DP source on the 3.5 mm output. |
| FR-07 | Phase 3 plays one AirPlay or DLNA stream on the 3.5 mm output. The protocol choice is [D-0025](decisions.md#d-0025-network-renderer). |
| FR-08 | Starting a mode stops the mode that was running. |
| FR-09 | A build selects one board profile. Pins for the other profiles are not in that image. |
| FR-10 | The skeleton image boots and logs the profile. It does not open a radio. |
| FR-11 | Phase 4 sends the 3.5 mm input to one AirPlay or DLNA listener. The protocol choice is [D-0019](decisions.md#d-0019-network-sender). |

## Non-functional

| Id | Requirement |
| --- | --- |
| NFR-01 | The target is the original ESP32, because A2DP needs Bluetooth Classic ([P-0003](pitfalls.md#p-0003-classic-bluetooth)). |
| NFR-02 | SBC is the codec that has to pass. AAC is not the first session ([P-0004](pitfalls.md#p-0004-sbc-first)). |
| NFR-03 | The bridge accepts 16-bit stereo at 44.1 kHz or 48 kHz and does not resample ([D-0006](decisions.md#d-0006-pcm)). |
| NFR-04 | Wi-Fi and Classic Bluetooth are not started together ([P-0002](pitfalls.md#p-0002-one-radio)). |
| NFR-05 | The panel and the bridge meet at commands and one snapshot. PCM stays in the bridge ([D-0008](decisions.md#d-0008-seam)). |
| NFR-06 | Development is `nix develop` on Linux. The container is optional ([D-0011](decisions.md#d-0011-devcontainer)). |
| NFR-07 | A passing compile is not a listening test and not a flash ([P-0045](pitfalls.md#p-0045-build-is-not-a-listening-test)). |
| NFR-08 | One battery pack powers a stack. Cells are not paralleled ([P-0021](pitfalls.md#p-0021-parallel-cells)). |
