[Nexo BO1](../README.md) / [Release](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/tag/v1.0.1)

# Nexo BO1 1.0.1

**14 December 2026** · First public Windows release · 32-bit client

[Download the installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.1/Nexo-BO1-1.0.1.exe) · [Verify and install](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.1/docs/install.md) · [See the gallery](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.1/docs/gallery.md)

## What is included

- Local Multiplayer and Zombies for two to four players. Two-player matches use horizontal views. Three and four seats have separate layouts.
- Mixed keyboard and gamepad lobbies, per-player prompts, local profiles and a pause vote for each player.
- Eight controller diagrams, Gamepad settings, supported-device vibration and RGB feedback.
- Shared graphics and input settings, speaker labels, subtitles, optional cinematic skipping, on-demand Multiplayer startup and local archive indexing.
- A reversible Windows installer that keeps the selected executable's filename and checks payload hashes.

## Fixes in 1.0.1

**Checkpoint recovery.** The game clears transient surface marks before rebuilding models from a checkpoint. The renderer validates bone indices and transforms before drawing attached marks. This addresses the Campaign failure reproduced on Cuba.

**Controller diagrams.** The settings page follows the active controller and uses centered front views. The guide distinguishes DualShock 4 V2 and DualSense Edge, and includes separate Xbox 360, One and Series pages. Updates remove only recognized legacy diagram files.

## Test matrix

| Area | What was checked |
| --- | --- |
| Packaging | Fresh checkout of the pinned engine, both Release modules, x86 imports, dependency hashes and 24 installed files. |
| Installer | Discovery, secondary Steam library parsing, custom filename, Unicode path, locked file, failed write with rollback, second install, restoration, corrupted Bink rejection and preservation of a sample save. |
| Campaign | The same Cuba checkpoint restored three times in a row in the 1.0.1 capture session. |
| Split-screen | Two, three and four views on Array and Kino der Toten, separate HUDs and unanimous pause. |
| Controller UI | Eight diagram pages plus switching among four simulated SDL devices. |
| Public build | Isolated startup from the installer test payload, Gamepad navigation, four-player Multiplayer and two-player Zombies with save and shutdown confirmation. |

The screenshots and tests used a Windows PC and virtual controllers. Some capture runs used the original 1.0.1 local build. The release rebuild uses a neutral compilation path to avoid embedding a personal profile path. The checksum below identifies the **public installer**.

```text
219bf9434b6733dfb69cfadc14a65c0b4f2647da93ac373000308fe634752978  Nexo-BO1-1.0.1.exe
```

## Known limits

The installer is in Spanish and unsigned. Use the [English guide](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.1/docs/install.md) for the exact buttons. This release targets local sessions. Campaign is single-player. Online matchmaking, full Steam achievement coverage, every Windows version and every device or adapter have not been validated. Physical rumble, USB and Bluetooth behavior, and light bars require hardware testing. Actual FPS depends on PC, settings and viewport count.

When upgrading from a private test build, keep your profiles and backups. The installer may identify the same version with different file hashes. Verify the path before repairing. For a clean return to the original game, use [Restore](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.1/docs/install.md#repair-or-restore).
