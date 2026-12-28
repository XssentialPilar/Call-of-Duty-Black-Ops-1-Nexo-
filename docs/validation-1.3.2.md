[NEXO BO1](../README.md) / [Release notes](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.3.2.md) / Verification

# NEXO BO1 1.3.2 test results

These checks used Windows processes on one PC. The network tests exercised the native transport with synthetic players and payloads. They do not measure rendering performance, input latency or play between separate households.

## NEXO Online P2P

| Check | Observed result |
| --- | --- |
| Full rooms over local TURN | One host and 17 guests in Multiplayer, one host and three guests in Zombies. Each guest completed 48 authenticated exchanges. |
| Concurrent disconnects | After changing the Windows UDP reader, 32 consecutive full Multiplayer rooms completed and every participant exited successfully. Two additional runs per mode passed with the repeatable full-room command. |
| Mixed connections | Three guests used a direct UDP path, a TURN relay and the WebSocket backup concurrently in the same room. Both modes passed. |
| Credentials | Host-only, guest-only and two-sided local TURN allocations worked. Bad relay credentials left the encrypted backup available. |
| Relay restart | Both modes continued through the local WebSocket backup and returned to TURN with no second invitation. The first verified reply after the forced stop took 172 ms in each run. |
| Allocation renewal | Each mode completed 990 verified exchanges in one session spanning the first allocation lifetime, invitation expiry and a 125-second idle interval. |
| Previous version | Both host and guest orientations with 1.3.1 passed direct and simulated WebSocket joins in Multiplayer and Zombies. Adaptive routing needs 1.3.2 at both ends. |
| Public itty.ws | With direct delivery blocked in the test, paste to verified roster took 4.203 s in Multiplayer and 3.594 s in Zombies. Each pair completed 48 encrypted exchanges. Both processes used the same PC and Internet connection. |

### What happened during interruptions

The stream test sent 540 separate 1,264-byte frames per run at 30, 60 and 120 updates per second. It interrupted delivery in one direction twice for 700 ms. The application never retried these frames. The transport could briefly repeat the same encrypted record. Each frame counted once after authentication.

| Route interrupted | Guest frames received, two runs per mode | Longest gap between guest frames |
| --- | ---: | ---: |
| Direct UDP | 2,159 / 2,160 | 157 ms |
| Local TURN | 2,160 / 2,160 | 140 ms |

These results include the handoff to a simulated WebSocket service. They give no guarantee of uninterrupted play or a particular ping. The public TURN provisioning helper used simulated API replies and a simulated credential store. A live third-party TURN account and a full match between remote PCs remain unverified.

## Installer

- Verified the x86 installer entry point and version 1.3.2.0, the launcher, both game modules and the compressed payload against its staged files. The package includes 34 game components, 43 UCRT components and six DirectX components.
- Checked all 14 language catalogs and their dialogs. Tested the optional TURN editor with simulated storage. The package includes no provider credentials.
- Ran the installer harness against disposable Steam and standalone fixtures, including a prior launcher, Unicode filenames, interrupted copy rollback, locked files, a damaged video library, restoration and save preservation. The harness uses test executables in place of the game.

[Reproduce the transport checks](build.md#per-player-transport-checks) · [Installer checksum](install.md#verify-the-download) · [Previous LAN and controller coverage](validation-1.3.0.md)
