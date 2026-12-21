[Nexo BO1](../README.md) / [Release notes](release-1.3.0.md) / Validation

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

## LAN sessions

Two Windows game instances ran on **one PC** with separate host and guest data. The guest joined by address with a password. In both modes the host ended the first match before the guest. Each side had to report a return to the lobby and entry into a second match. Both processes exited successfully in both tests.

| Mode | Host returned | Guest returned | Both entered the next match |
| --- | --- | --- | --- |
| [Multiplayer · Nuketown](media/v130/mp-return.png) | Passed | Passed | Passed |
| [Zombies · Kino der Toten](media/v130/zm-return.png) | Passed | Passed | Passed |

The seat limits are 18 for Multiplayer and four for Zombies. [Guest identity checks](../tools/tests/guestid.cpp) exercise slot assignment. The gameplay runs used two seats. The results do not measure a full room on separate PCs, interference on Wi-Fi, or performance on every map. Closing the host process ends the room.

## Controllers

The [Win32 controller test](../tools/tests/controllers_win32.cc) used SDL virtual devices with the bundled input backend. The test covered all 17 guide layouts, up to four ports together, removal and reconnection, sticks, triggers, buttons, selected extra inputs and simulated gyroscope reports. The model checks also cover variants that share a diagram and devices that expose a virtual identity.

[In-game screenshots](gallery-1.3.0.md#controllers) show the layout browser. These tests verify software handling of the supplied device reports. Physical USB, radio, adapter, firmware, rumble and motion behavior still need checks on the specific hardware. [Troubleshooting](controllers.md#if-a-controller-looks-wrong).
