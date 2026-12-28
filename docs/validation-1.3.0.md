[Nexo BO1](../README.md) / [Release notes](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.3.0.md) / Validation

# What was tested for 1.3.0

## Windows installer

The 32-bit Windows game package was built from the patched engine and the repository overlay. All 59 patches were reapplied to the base tree and the reconstructed sources matched the build inputs. The launcher checks the version of both game modules. Keep the three files together when updating.

| Check | Result |
| --- | --- |
| Package checks | 34 passed, including Steam library handling, backup, recovery and language switching. |
| Languages | All 14 installer catalogs and their controls were checked. [Screens](languages.md) |
| Standalone upgrade from 1.2.9 | Passed. The launcher and both game modules changed. The restoration check compared 52 files. |
| Steam upgrade from 1.2.9 | Passed with the separate launcher. The restoration check compared 54 files. |
| Recovery | The isolated upgrade tests included interruption, reapplication, restoration and preservation of existing configuration and profile data. |

[Verify the downloaded installer](install.md#verify-the-download). SHA-256 of `Nexo-BO1-1.3.0.exe`

`3d468366f80365e7adc48721d01fc8bf5fe2c250f9810916fce898150d2de9c7`

## NEXO Online P2P

The 1.3.0 game modules ran as host and guest on one Windows PC. The [private room test](../engine/overlay/src/ui/bo1_online_qa.inl) passed a generated invitation between the two processes without using the Windows clipboard. It exercised the same join handler as **Paste Link** with a password, checked both seats and renewed the invitation with a guest present. The host ended gameplay first and stayed in the lobby.

| Mode | Guest admitted | Both returned to the room | Both entered the second match |
| --- | --- | --- | --- |
| [Multiplayer · Nuketown](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/media/v130/nexo-p2p-mp-lobby.png) | Passed | Passed | Passed |
| [Zombies · Kino der Toten](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/media/v130/nexo-p2p-zm-lobby.png) | Passed | Passed | Passed |

Both runs used direct local routes without STUN. They confirm the in-game flow on this setup. They do not establish connection times or success rates between separate Internet connections. The [retry and room closure screens](play.md#connection-status) come from separate tests with an unavailable host.

### Local P2P Puente build

`Nexo-BO1-1.3.0-P2P-Puente.exe` is a local Windows installer with SHA-256 `147f34c4adb1dbf9d23330a7ce3fdd9d9a2a418710a6399cd7f7711021953fcf`. It keeps the 1.3.0 launcher. An upgrade from Directo changed only `BO1-Multiplayer.dll` and `BO1-Story.dll`. All 34 installer checks passed, including interruption recovery, repeat installation, exact restoration, save preservation and 14 language catalogs. The two archived module hashes matched the previous installation and the installer reported zero outstanding changes after the upgrade.

#### Two game processes with the real bridge

Each run used an isolated host and guest on the same Windows PC, one new room link and the actual itty.ws service over TLS. A test-only adapter sent ICE traffic to a silent loopback socket, disabled real STUN lookups and kept router requests local. Both sides reported one relayed connection. The installed modules exclude the test adapter and the local WebSocket override.

| Mode | Paste to verified roster | Result |
| --- | ---: | --- |
| Multiplayer, open room | 3.032 s | Both played, returned to the lobby after the host ended the match first, and entered a second match. |
| Zombies, password protected | 4.406 s | The network portion took 3.249 s. Both played, returned with the same group, and entered a second match. |

These are single observations on one PC. Two independent residential networks, different providers and longer sessions can behave differently. Loading a map takes additional time. A relay outage can prevent play when no usable direct route exists.

Separate copies of the installed modules also completed a match, lobby return and replay on direct routes in both modes. In Multiplayer, the automatic option selected the direct path. Zombies used local addresses with a room password. Reapplying the 59 engine patches and copying the repository overlay reproduced all 334 compared inputs after line-ending normalization.

#### Isolated transport tests

| Case | Verified result |
| --- | --- |
| Full rooms with UDP blocked | A local simulated bridge admitted 17 Multiplayer guests in 2.406–4.719 s and three Zombies guests in 2.313–2.422 s, in addition to the host. Each completed 48 private echoes. Capacity testing stayed off the public service. |
| Direct priority | Both modes used a working direct route with the bridge connected and with it offline. Legacy links opened zero bridge connections. A guest opting out made no bridge connection. |
| Service limits and redirects | Simulated HTTP 429 and 307 responses established zero WebSocket sessions in either mode. Both players continued over direct UDP. After HTTP 429 each side stopped requesting the bridge for that room. |
| Mixed room | Two guests pasted the same invitation. One used direct UDP and the other used the simulated bridge. Both exchanged 48 private echoes with the same host in each mode. |
| Network changes | Both modes switched from the bridge to UDP and recovered after loss of the simulated mapping. The two WebSocket endpoints also reconnected after the host rotated the link. |
| Admission and cancellation | A silent route produced no verified guest during the 30 s attempt and 90 s retry. A changed invitation invalidated old requests. Altered or repeated messages failed to update the authenticated sender. |
| Limits | The earlier two-mode in-game loopback run peaked at 320 messages per 10 seconds per connection. The [service terms](https://ittysockets.com/terms) list 500 in that interval. The transport limits batches to 48 KiB before encoding and spaces sends at least 28 ms apart. |

[Player instructions](play.md#automatic-connection-with-one-room-link) · [Cómo conectarse](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/guia-1.3.0.md#un-solo-enlace-incluso-si-el-router-bloquea-la-entrada) · [Test commands](build.md#automatic-bridge-checks)

### Local P2P Directo build

`Nexo-BO1-1.3.0-P2P-Directo.exe` changes only the Multiplayer and Story/Zombies modules relative to the 1.3.0 package. Installer SHA-256 is `33096a93712f44b39549c177ca6c383e2363a91d998203472b2ce590d4f4baef`. The isolated installer test verified interruption rollback, repeated installation without duplicates, exact restoration and all 14 language catalogs.

| Test | Observed result |
| --- | --- |
| Two game processes on one PC | Only the host's room link was transferred through local test memory. From paste to verified roster, Multiplayer took 1.047 s and Zombies took 2.547 s including test password entry. Neither guest had to generate or return a link. |
| Host ends match first | In both modes, both players returned to the lobby and entered a second match. |
| Simulated gateways | Both modes connected through the sole advertised endpoint after the first UDP packet was dropped. The simulated lease used zero STUN lookups. The fallback used one local STUN lookup. Verification took 3.47–3.53 s, with 48 fragmented echoes per run. |
| Capacity | In a local Multiplayer transport test, 17 guest processes used one room invitation. All reached the verified roster in 1.219–3.594 s. Zombies also passed with three guest processes. |
| Blocked path | A silent socket admitted nobody during the 30-second attempt and 90-second retry. The test released the pending connection at 120 seconds. |
| Revoked link in Multiplayer | The game displayed the no-response result after the two attempts. Pasting a valid host invitation in the same screen reached the verified roster in 1.157 s. Closing the lobby then produced the separate room-ended notice. |
| Host network | A Zombies lobby obtained a public candidate without a confirmed router lease. Both game processes were on the same PC. A remote player's ability to reach this host from a separate ISP remains unverified. |

[One-link instructions](play.md#automatic-connection-with-one-room-link) · [Test commands](build.md#direct-connection-checks)

### Local P2P Enlaces build

`Nexo-BO1-1.3.0-P2P-Enlaces.exe` updates the two game modules. Local installer SHA-256 is `d0b1236dbeeee29154fbce75b80d491f436f8d77a0ded921eb0661cc89fb81ba`. Installation, rollback after an interrupted copy, reinstallation and exact restoration passed on an isolated game copy.

In both Multiplayer and Zombies the in-game test opened **F1** and sent the Ctrl+V character event. The host rejected a room link, explained which link to use, then accepted the guest link. The guest reached the authenticated lobby and received the room closure notice. Multiplayer exercised simultaneous checks. Zombies also exercised cancellation and password entry.

The UI tests used an in-memory invitation. Separate tests fed UTF-16 text to the clipboard parser, including chat timestamps, line breaks and invisible spacing. They also exercised multiple links, mismatched modes, missing terminators and altered payloads. The tests did not read or write the personal clipboard or exchange messages through a live chat app.

In a local Zombies simulation with restricted inbound UDP and stable ports, the test held the guest invitation for 34 seconds. The roster was verified 36.2 seconds after link creation. This includes delivery time. A connection between the two players' home networks remains unverified.

### Local P2P Inverso build

The following checks apply to `Nexo-BO1-1.3.0-P2P-Inverso.exe`, a separate local build. The public 1.3.0 installer above predates these changes. Both PCs need the updated modules for guest links. [Player instructions](play.md#automatic-connection-with-one-room-link) · [Test commands](build.md#direct-connection-checks)

| Check | Observed result |
| --- | --- |
| Guest link | The guest created a single-use invitation. The original host initiated contact and retained control of the room. Cancellation released the pending invitation. |
| In-game replay | MP used simultaneous checks after an unavailable initial invitation. Zombies used a guest link with a password. In both modes the host ended the first match, both players returned to the lobby and both entered a second match without exchanging another link. |
| Two simulated UDP gateways | Each gateway dropped incoming traffic until its peer sent a packet. With stable mappings and a two-second delay before delivering the guest link, MP and Zombies verified the roster in 4.2–4.8 seconds over two runs. Each run completed 48 fragmented exchanges with additional loss and delay. |
| Silent endpoint | The MP transport test exhausted the 30-second window and a single 90-second retry. It reported no connected peer or authenticated channel and returned to idle after cleanup. |
| Delayed host | In both modes, the host began processing requests after 32 seconds. The guest received the verified roster during the retry. |
| Capacity | The MP transport test admitted 17 local guest processes. Gameplay tests used two players. |
| Router leases | Local PCP, NAT-PMP and UPnP fixtures covered creation, renewal and removal. Tests rejected permanent leases and occupied UPnP ports. |
| Installer | The package changed only the Multiplayer and Story modules. The isolated installer test covered rollback, reinstallation and exact restoration. |

All checks ran on one Windows PC. The gateway simulation used loopback sockets and stable port mappings. A public address found through STUN does not establish that a remote peer can reach that address. Tests across two residential networks are still pending.

## LAN sessions

Two Windows game instances ran on **one PC** with separate host and guest data. The guest joined by address with a password. In both modes the host ended the first match before the guest. Each side had to report a return to the lobby and entry into a second match. Both processes exited successfully in both tests.

| Mode | Host returned | Guest returned | Both entered the next match |
| --- | --- | --- | --- |
| [Multiplayer · Nuketown](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/media/v130/mp-return.png) | Passed | Passed | Passed |
| [Zombies · Kino der Toten](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/media/v130/zm-return.png) | Passed | Passed | Passed |

The seat limits are 18 for Multiplayer and four for Zombies. [Guest identity checks](../tools/tests/guestid.cpp) exercise slot assignment. The gameplay runs used two seats. The results do not measure a full room on separate PCs, interference on Wi-Fi, or performance on every map. Closing the host process ends the room.

## Controllers

The [Win32 controller test](../tools/tests/controllers_win32.cc) used SDL virtual devices with the bundled input backend. The test covered all 17 guide layouts, up to four ports together, removal and reconnection, sticks, triggers, buttons, selected extra inputs and simulated gyroscope reports. The model checks also cover variants that share a diagram and devices that expose a virtual identity.

[In-game screenshots](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.3.0.md#controllers) show the layout browser. These tests verify software handling of the supplied device reports. Physical USB, radio, adapter, firmware, rumble and motion behavior still need checks on the specific hardware. [Troubleshooting](controllers.md#if-a-controller-looks-wrong).
