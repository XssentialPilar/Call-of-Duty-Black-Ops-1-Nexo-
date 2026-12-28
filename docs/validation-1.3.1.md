[NEXO BO1](../README.md) / [Release notes](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.3.1.md)

# 1.3.1 test results

## NEXO Online P2P

These tests exercised the Windows transport in separate processes on one PC. The live test contacted itty.ws over TLS with synthetic players and no direct path. The remaining scenarios used local sockets. The [earlier bridge build](validation-1.3.0.md#local-p2p-puente-build) also has in-game coverage. The 1.3.1 results below do not measure gameplay between two distant households.

| Check | Multiplayer | Zombies |
| --- | --- | --- |
| Live encrypted bridge, paste to verified roster | 3.500 s | 3.328 s |
| Live authenticated echoes | 48 | 48 |
| Offline full roster, including host | 18 | 4 |
| Same host with one direct and one relayed guest | Passed | Passed |
| Upgrade to UDP, lose the mapping and recover through the bridge | Passed | Passed |
| Reconnect both WebSockets after invitation rotation | Passed | Passed |
| Expiring link, 265 encrypted echoes from first to last | 132.032 s | 132.078 s |

The one-minute invitation expired during each long test. Active peers continued past the 120-second **inactivity** threshold. This is a regression test for those two boundaries. There is no fixed NEXO session duration in the active transport. Disconnection, host exit, the game mode timer and [service limits](https://ittysockets.com/terms) remain possible.

## Timing and stability

Three alternating runs used the same local relay and the same 48-echo test for each build. Times below measure the span from the first to the last verified response, in milliseconds. This is a sequential exchange test. It includes application scheduling, encryption and relay processing.

| Mode | Previous bridge | 1.3.1 | Median change |
| --- | --- | --- | --- |
| Multiplayer | 2313, 2312, 2297 | 2250, 2235, 2234 | 2312 → 2235 ms |
| Zombies | 2281, 2328, 2266 | 2250, 2235, 2234 | 2281 → 2235 ms |

The separate live runs took 11.515 s and 11.328 s across the same 47 intervals. A distant bridge may add significant delay. These values cannot predict the in-game ping. The comparison used the previous local Puente transport, since the original public 1.3.0 installer lacked the bridge.

- The outbound scheduler uses a monotonic clock and a local high-resolution timer when supported. The minimum send spacing fell from 28 to 23 ms. Each send schedules the next from the actual send time. Messages remain below the [published rate and size limits](https://ittysockets.com/terms) at the sender.
- Pending outbound packets age out after 240 ms and inbound packets after 500 ms. These limits apply to local queues. They cannot retract bytes already sent over TCP.
- Authenticated UDP probes run every 300 ms. The route becomes suspect after 1050 ms without a fresh probe, down from 2100 ms. Recovery needs two fresh probe sequences within 650 ms. Scheduling and network delays can increase the actual switch time.
- The fixture checks challenge binding, tampering, replay, stale queues, a single delayed probe, direct priority, legacy links, guest opt-out, policy refusal and redirects. Router simulations passed temporary port renewal and cleanup. The separate secure LAN and filtered ICE suites also passed, including packet loss and delay. [Reproduction commands](build.md#automatic-bridge-checks)

## Windows installer

The launcher and both Win32 modules were built from the pinned source with the 1.3.1 version check. Private symbol checks passed for all three. Packaging verified the dependency hashes, 34 game payload entries and 14 language catalogs. The isolated installer harness passed 34 checks including Steam handling, interrupted installation, repair, rollback, preservation of a test save and language switching.

[Installer and checksum](install.md#verify-the-download) · [Source build](build.md)
