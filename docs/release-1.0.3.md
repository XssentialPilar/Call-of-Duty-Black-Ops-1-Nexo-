[Nexo BO1](../README.md) / [GitHub release](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/tag/v1.0.3)

# Nexo BO1 1.0.3

**14 December 2026** · Windows · Local Multiplayer and Zombies

[Download the installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.3/Nexo-BO1-1.0.3.exe) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.3/SHA256SUMS.txt) · [Installation and recovery](install.md) · [Screenshots](gallery-1.0.3.md)

This update changes the launcher and both game modules. Close the game and back up your saves before upgrading. A working Windows installation of **Call of Duty: Black Ops (2010)** is required.

> [!IMPORTANT]
> Steam library users should select the original `BlackOps.exe`. Play Nexo using `NexoBO1.exe`. If an older patch replaced the original, [restore it before updating](install.md#steam-libraries-in-103).

[![Gamepad settings for Xbox Series and DualSense Edge](media/controllers.webp)](gallery-1.0.3.md#controller-layouts)

## Controls

Focus **Stick Layout** or **Button Layout** under **Settings → Controls → Gamepad**. Both use the current front view. The button legend reads all 16 primary bindings. The stick legend reads the movement and camera axes and the inversion setting. Choosing a preset changes its bindings immediately. A mouse click can take over navigation while the diagram keeps the most recently used connected controller.

The game supplies four stick presets and five button presets. Nexo uses the same renderer for the eight front views. An adapter, remapper or Steam Input can present a physical controller as a different model. In that case the diagram follows the device Windows exposes. The F1 reference lets the player browse other models independently.

Controller prompts now use edge smoothing on upload, alpha-weighted 8 px and 4 px levels, and trilinear filtering. This applies to the prompt atlas in menus and in play. It leaves the scene’s anti-aliasing setting unchanged.

## Local matches

[![Four-player and two-player pause screens](media/pause.webp)](gallery-1.0.3.md#local-pause)

The Multiplayer pause menu and After Action Report now use the XP track as the origin for the blue fill and marker. Rank icons stay beside the bar. [See both screens](gallery-1.0.3.md#multiplayer-progress).


The host opens the native pause menu. Each guest has a separate **Resume Game** and **Controls** menu. A player can review the controls without sending commands to the host. Only a full set of local menus pauses the match. Resuming from any seat restarts the simulation.

A supported Sony RGB controller uses a seat color in play, amber in pause, a flash on damage and a slow red pulse at low health. Vibration is independent. Output is sent through SDL with color deduplication, a minimum interval between regular updates and backoff after failed writes.

## Installation

The installer icon adds **Black Ops 1** below the original N at 48 px and above. The 16, 24 and 32 px sizes retain the original monogram.

- Inside a Steam library, select the original BlackOps.exe. Use Steam for the original game and NexoBO1.exe for local play. The installer keeps BlackOps.exe and BlackOpsMP.exe intact. Restore any previously replaced Steam executable before upgrading.
- Other supported installations keep the selected launcher name. The launcher and both runtime modules form one versioned set. If a module is missing or mismatched, run the same installer to repair it.
- Keep this installer for recovery. **Restore** rolls back the changed installation files saved by that installation. Player profiles are outside this transaction.

The optional Steamworks integration requires an active, supported Steam app context. It checks the signed-in user's existing entitlement. The standalone launcher does not transfer a license or guarantee achievements. See [Steamworks API initialization](https://partner.steamgames.com/doc/sdk/api) and [ISteamApps](https://partner.steamgames.com/doc/api/ISteamApps#BIsSubscribedApp).

## Verify the download

The installer is unsigned. Follow the [PowerShell verification steps](install.md#verify-the-download) and compare the SHA-256 before running it.

```text
82c0d04dbd93fca3f2c19e7d210f60906253ec2bde8863b4d88cd7bc6547f312  Nexo-BO1-1.0.3.exe
```

## Verification

| Area | Checks completed |
| --- | --- |
| Gamepad | Cycled four stick and five button presets with the mouse on virtual Xbox Series, DualShock 4 V2 and DualSense Edge devices. |
| Local pause | Tested Array and Kino der Toten with two, three and four players. Verified clock advancement, a stable clock during the shared pause and subsequent resumption. |
| Light and vibration | The virtual SDL test recorded 16 LED callbacks and 8 rumble callbacks. Physical brightness, wireless transport and third-party remapping require hardware testing. |
| Prompt filtering | Checked 160 tiles across 852 texture levels for coverage, opaque detail, pitch padding and alpha-weighted reduction. |
| XP bar | Passed 128 checks across both menu geometries, eight widths and eight amounts of progress. |
| Installer | Passed 34 checks covering installation, backup and restore, interruptions, conflicts, Steam library handling and all 14 languages. Verified 24 installed files and 12 unchanged profile and settings files in a local upgrade. |
| Modules | Rejected an older module and a Multiplayer module in the Story slot before the engine started. |

The Steam library test used an isolated folder and checked both original executables by SHA-256. It does not establish Steam overlay, achievement or online service compatibility. Campaign remains single-player. Use the original installation for official online play.

[Build and run the tests](build.md#testing) · [Earlier releases](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases) · [Report a problem](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)
