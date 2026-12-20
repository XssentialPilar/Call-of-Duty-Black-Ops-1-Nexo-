<p align="center">
  <img src="docs/media/cover.webp" width="100%" alt="Nexo BO1 1.1.0 — Local split-screen for Call of Duty Black Ops on PC">
</p>

<p align="center">
  <strong><a href="https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.1.0/Nexo-BO1-1.1.0.exe">Download for Windows</a></strong>　·　<a href="docs/install.md">Installation &amp; restore</a>　·　<a href="docs/play.md">Player guide</a>　·　<a href="docs/gallery.md">Full gallery</a>　·　<a href="docs/build.md">Build from source</a>
</p>

# Nexo BO1

Play **Multiplayer and Zombies with two to four people on one PC**. Bring a controller for each player, or let Player 1 use the keyboard and mouse. Campaign remains single-player.

Nexo is an unofficial Windows patch built on [OpenBLOPS-NX](https://github.com/HDErick/OpenBLOPS-NX). It uses the maps, videos and language files in your existing **Call of Duty: Black Ops (2010)** PC installation. You need the game and any DLC you want to play.

**[What's new in 1.1.0](docs/release-1.1.0.md)** · Move each camera to a monitor or TV, send its audio to a separate device and play with bots. Guest minimaps now track their own Spy Plane sweeps. [Explore 28 captures](docs/gallery-1.1.0.md).

> [!IMPORTANT]
> Back up your saves and close the game. The [Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.1.0/Nexo-BO1-1.1.0.exe) is unsigned. [Check its SHA-256](docs/install.md#verify-the-download) before running it.

[![Three local players on the monitor and one on the TV](docs/media/second-screen.webp)](docs/gallery-1.1.0.md#two-displays)

## Install in your language

The offline installer starts in your Windows display language when supported. Use the selector in the upper right to switch between [14 languages](docs/languages.md). Your game language and saves stay as they are.

[![Nexo BO1 installer with the language selector, game path and backup controls](docs/media/installer.webp)](docs/languages.md)

## Start a local match

1. Run the installer, select the main game executable and check the proposed destination. Choose **Install Nexo** and confirm.
2. Start Nexo using the table below. Open **Multiplayer → Split Screen** or **Zombies → Split Screen**.
3. Each guest presses **A** on Xbox or **Cross** on PlayStation and chooses a different local profile.
4. Choose a map and select **Start Match**.

| Where the game is installed | How to start Nexo |
| --- | --- |
| Steam library | Run `NexoBO1.exe` in the game directory. Steam still launches the original game. |
| Other compatible PC installation | Use your usual shortcut. Nexo backs up the selected executable and replaces it under the same name. |

**Did an older patch replace your Steam executable?** [Restore the original before upgrading](docs/install.md#steam-libraries).

[![Multiplayer and Zombies lobbies with separate controller prompts](docs/media/join.webp)](docs/play.md#join-and-choose-profiles)

## Choose where each player sees and hears the game

Set Windows to **Extend**. During the match, pause with the controller you want to move. Open **Settings → Player Display** and select a screen. To hear that camera on the TV or headphones, select the playback device in **Player Audio** as well. Everyone starts on the Windows default audio device. [Controls and routing](docs/play.md#player-display-and-audio).

[![Player 2 selects a television and HDMI audio](docs/media/players.webp)](docs/gallery-1.1.0.md#player-outputs)

## Set up a team

In **Multiplayer → Split Screen → Edit Game Options → Bot Settings**, choose friendly and opposing bots. Guests can join Player 1 or choose a team. [Set up a bot match](docs/play.md#play-against-bots-in-multiplayer).

In **Zombies → Solo → AI Survivors**, bring one to three companions and choose a skill level from Recruit to Veteran. [How companions play](docs/solo-survivors.md).

[![AI Survivors settings and character names on Kino der Toten](docs/media/survivors.webp)](docs/gallery-1.1.0.md#zombies-solo)

## Controllers and keyboard

Before confirming seats, move between mouse, keyboard and gamepads. The lobby locks each device to its player. Back out to choose a different host device. **F1** opens the layout guide in Settings. **F2** opens Gamepad options.

[![Xbox Series button assignments and DualSense Edge stick axes](docs/media/controllers.webp)](docs/gallery-1.0.3.md#controller-layouts)

Choose **Stick Layout** or **Button Layout** to see live assignments. [Compare four stick presets and five button presets](docs/gallery-1.0.3.md#controller-layouts). The F1 guide includes eight controller views. Model detection, vibration and light bars depend on what the device and driver report. [See mappings and hardware limits](docs/play.md#controllers).

**Checking the scores?** Hold the [scoreboard button for your controller](docs/play.md#guest-controls). Use the D-pad to scroll. Other players keep their own view.

[![Four views on Nuketown and three guest scoreboards](docs/media/radar.webp)](docs/gallery-1.1.0.md#multiplayer)

## Pause a shared game

**Esc**, **Start**, **Menu** or **Options** opens the menu in your view. Other players can keep playing. Once everyone opens a menu, **GAME PAUSED** confirms the match has stopped. Anyone can resume. Only Player 1 can restart or end the match.

[![Player 2 opens the Zombies menu and four players pause Multiplayer](docs/media/pause.webp)](docs/gallery-1.0.4.md#pause-and-resume)

## Display and accessibility

Set resolution, refresh rate and frame sync in Graphics. In Game, choose whether to show subtitles, identify speakers or skip cinematics. Supported preferences carry across modes. **Alt+Enter** switches between fullscreen and windowed play.

[![Game and Graphics settings captured at 1920 × 1200](docs/media/settings.webp)](docs/play.md#display-and-dialogue)

## Project information

| Looking for | Start here |
| --- | --- |
| Screenshots in all 14 languages | [Installer languages](docs/languages.md) |
| Installation, repair or removal | [Windows guide](docs/install.md) |
| Controls, profiles and pause rules | [Player guide](docs/play.md) |
| Real captures and controller comparisons | [Screenshot gallery](docs/gallery.md) |
| Compatibility and test coverage | [Release notes](docs/release-1.1.0.md) · [Test coverage](docs/validation-1.1.0.md) |
| Source, dependencies and build steps | [Developer guide](docs/build.md) |
| Authors, artwork and third-party notices | [Credits](docs/credits.md) |

Nexo targets local play. Official matchmaking, anti-cheat compatibility and Steam achievements in every mode are unverified. Use the original game for official online play. [Report a reproducible issue](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose).

Code is distributed under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights. This community project is independent of Activision and Treyarch.
