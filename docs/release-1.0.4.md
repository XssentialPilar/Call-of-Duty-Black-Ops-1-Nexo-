[Nexo BO1](../README.md) / Release notes / 1.0.4

# Nexo BO1 1.0.4

Guests can open their own scoreboard, use the D-pad and bring up the game’s pause menu in their view. This release also fixes a Multiplayer crash after a slot change and brings every Zombies view into sync at Game Over.

[Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.4/Nexo-BO1-1.0.4.exe) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.4/SHA256SUMS.txt) · [Installation and restore](install.md) · [16 screenshots](gallery-1.0.4.md) · [Changes since 1.0.3](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/compare/v1.0.3...v1.0.4)

[![A guest opens the Zombies menu and four players pause Multiplayer](media/pause.webp)](gallery-1.0.4.md#pause-and-resume)

## What changed

- **Multiplayer** checks for an invalid item index before processing a timed event after a slot change. The fix targets the recorded crash.
- **Guest controls** now route D-pad actions and scoreboard input to the assigned player. Hold Back, View, Select, Share or Create to see scores. Supported PlayStation controllers can also use a touchpad click. [Button guide](play.md#guest-controls).
- **Local pause** opens the native menu in each player's view. The game keeps running until everyone opens a menu. The **GAME PAUSED** badge confirms the simulation has stopped. Any player can resume. Only Player 1 can restart or end the match.
- **Zombies** distinguishes a single down from the end of the match. At Game Over, every view shows a monochrome world, the HUD keeps its colors and revive prompts clear. Color returns on restart.
- **Controller feedback** handles overlapping effects and keeps motor timing and supported light bars independent for each seat.
- **Frame timing and saves** now use fractional frame deadlines, separate Direct3D 9 completion queries, bounded spare buffers for slow writes and scheduled preference and statistics updates. High-detail texture requests taper with distance in split screen.

## Update on Windows

Close the game and back up saves and settings. Install the complete package over a compatible installation so the launcher and both game modules stay together. Keep the recovery folder. [Follow the upgrade guide](install.md).

In a Steam library, select the original `BlackOps.exe` and launch local play with `NexoBO1.exe`. If a legacy patch replaced the Steam executable, restore it first. Outside Steam, a compatible installation keeps its selected launch filename.

The 14-language installer is unsigned. It requires the installed PC game and any DLC you want to play. [Check SHA-256 before running](install.md#verify-the-download).

```text
e56f320e2d59e6c3ed86f469bd70489c8d3f51dddd2c63d58e2d48bdc66ff956  Nexo-BO1-1.0.4.exe
```

## Verification

| Check | Coverage |
| --- | --- |
| Native tests | Nine programs passed on x86 and x64 with assertions enabled. |
| Installer | 34 checks passed on a disposable fixture, including Steam file preservation, interrupted installation, restore and all 14 language selections. |
| Guest input | Five virtual-controller sessions on Array and Kino across two, three and four seats. The host received zero unintended D-pad actions. |
| Zombies | Two and four views on Kino der Toten, three on Five. All nine views returned to their original midtone saturation after restart. |
| Campaign | The follow-up Cuba run restored a checkpoint three times. Two earlier device creation attempts timed out. |

**Known limits.** A first-scene stall remains reproducible on Kino. In the recorded background sessions, the two synchronized FPS samples were lower than baseline. Physical feedback and touchpad support depend on the controller and driver. The tests do not establish a universal performance gain, full Steam service compatibility or coverage of every map.

[Timing data and build coverage](validation-1.0.4.md) · [Build from source](build.md) · [Report a reproducible issue](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)
