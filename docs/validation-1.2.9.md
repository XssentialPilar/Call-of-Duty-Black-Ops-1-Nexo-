[Nexo BO1](../README.md) / [1.2.9 release](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.2.9.md) / Validation

# What we tested in 1.2.9

## LAN sessions

The tests ran separate host and guest processes on one Windows PC using isolated profiles, game UDP sockets and the same launcher and modules as the installer. The host used simulated additional controllers. The counters below are local application messages from the last sample of each process. They are asynchronous and cannot measure network loss.

| Room | Entry | Host sent / received | Guest sent / received |
| --- | --- | ---: | ---: |
| Nuketown, four local players and one guest | Direct address, password | 627 / 1,824 | 1,824 / 605 |
| Kino der Toten, three local players and one guest | Local listing, open | 541 / 1,618 | 1,600 / 538 |

Each of those pairs entered gameplay and completed both lobby-return checks. An additional late Zombies guest spectated a player in the current round. That verifies spectator entry only. The test did not establish the next-round spawn. In a late Multiplayer run, the fifth player entered and had an active camera. A separate split-screen host test confirmed four independent Multiplayer spawns.

**Return timing.** Two more Multiplayer runs reached gameplay but did not complete the guest return check. The host initiated departure before the guest's scripted exit. The host returned and the guest timed out in the test harness. Do not assume an automatic return in that order. Keep the host in the room, return guests first and reopen LAN Party if necessary. A clean pass in another run does not resolve this case.

**Network scope.** These trials do not measure a physical LAN, wireless congestion, latency between PCs or maximum room capacity. Up to five seats were observed in Multiplayer. Sixteen is the configured room limit.

## Individual views

The camera traces below came from the 1.2.9 game at 1920 × 1200 with 8× MSAA. The [projection check](../tools/tests/check_ads.py) passed for each local seat. The [gallery](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.2.9.md#individual-cameras) lets you compare full frames.

| Scene | Camera | Field of view at rest | Field of view while aiming |
| --- | --- | ---: | ---: |
| Nuketown | Player 1, Olympia | 65° | 50° |
| Nuketown | Players 2–4, MP5K | 65° | 50° |
| Kino der Toten | Players 1–3, M1911 | 65° | 65° |

The field of view is weapon dependent. The engine also records the focus and weapon depth values used while aiming. Earlier 1.2.6 tests exercised visibility and shadow selection with three Zombies and four Multiplayer cameras. The observations cover these scenes and do not establish identical frame rates or image quality on every map or GPU.

## Input and storage

- 17 layout screens were captured in-game at 1920 × 1080. Input tests used virtual or simulated devices. Bluetooth, physical sensors, haptics and rear buttons depend on the hardware and driver.
- Each native layout test covered 816 placements and 67,728 hit tests. Prompt tests read 160 original and 288 additional tiles, covering 2,580 texture levels.
- The Win32 keyboard fixtures used an isolated clipboard in both modules. They tested field selection, masked and revealed passwords, selection ranges, Unicode paste and password-copy restrictions.
- Profile tests on x86 and x64 checked migration from older files, readback, multiple writers, recovery after damage to one generation and refusal to overwrite data after damage to both. The record format keeps eight profiles per mode. Losing the Windows account or both copies can prevent recovery.

## Transport

The game logs reported Mbed TLS 4.1.2, TF-PSA-Crypto 1.1.2, J-PAKE P-256 and DTLS 1.2 with AES-128-GCM. No bad records were reported in the sampled game channels above. The in-process Win32 transport test covered cookies, retransmission, bidirectional payloads, duplicate and reordered records, different keys, mismatched session context and twelve fresh connections after errors. Separate LAN fixtures exercised one and three guests, including a 1 MiB test password. These are functional checks. The host processes game data and room discovery exposes local metadata. [Protocol details in Spanish](seguridad-lan.md).

## Installer and build

- All 18 standalone C++ tests passed on x86. The 17 applicable tests also passed on x64. The DTLS test uses the same Win32 libraries as the game.
- The engine reconstruction matched the pinned base, ordered patches and overlay across 3,173 files, with one line-ending difference.
- All 14 installer catalogs passed validation with 88 entries each. The package passed 34 installer checks. The installer is unsigned.
- Updating and restoring isolated 1.2.8 test installations preserved the original 52 standalone files and 54 Steam files. This was a rollback exercise with the previous test build. Back up saves before updating from an older public version.

[Build and test instructions](build.md) · [Installation](install.md) · [Report a reproducible issue](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)
