# NEXO BO1 1.3.1 · Online P2P, LAN Party and split-screen

<p align="center">
  <strong><a href="https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.1/Nexo-BO1-1.3.1.exe">Download for Windows</a></strong>　·　<a href="docs/install.md">Installation &amp; restore</a>　·　<a href="docs/play.md">Player guide</a>　·　<a href="docs/gallery.md">Full gallery</a>　·　<a href="docs/build.md">Build from source</a>
</p>

**NEXO Online is live for Multiplayer and Zombies.** Host a private match on your PC and send one link to the group. With **Automatic** selected, guests can join directly or through an encrypted bridge if their network blocks direct connections. No Plutonium account or return link is required.

NEXO sets no time limit on active sessions. An invitation can expire without interrupting play. You can also play over a LAN or share a screen with two to four players. Campaign is single-player.

Nexo is an unofficial Windows patch built on [OpenBLOPS-NX](https://github.com/HDErick/OpenBLOPS-NX). It uses the maps, videos and language files in your existing **Call of Duty: Black Ops (2010)** PC installation. You need the game and any DLC you want to play.

**[What’s new in 1.3.1](docs/release-1.3.1.md)** · [NEXO Online P2P](docs/play.md#nexo-online-p2p) · [LAN lobby return](docs/lan-party.md#play-again-with-the-same-group) · [Controller detection](docs/controllers.md) · [Gallery](docs/gallery.md) · [Guía en español](docs/guia-1.3.1.md)

> [!IMPORTANT]
> Back up your saves and close the game. The [Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.1/Nexo-BO1-1.3.1.exe) is unsigned. [Check its SHA-256](docs/install.md#verify-the-download) before running it.

## NEXO Online P2P

In **Multiplayer** or **Zombies**, open **Online**. Private NEXO rooms work without a Plutonium account. Use the same game mode and version as your friends.

| Multiplayer · Online | NEXO P2P · Zombies |
| :---: | :---: |
| [![Private match actions in the Multiplayer Online menu](docs/media/v130/online-mp.png)](docs/media/v130/online-mp.png) | [![Kino der Toten with a host and guest ready in NEXO P2P](docs/media/v130/nexo-p2p-zm-lobby.png)](docs/media/v130/nexo-p2p-zm-lobby.png) |

- **Host** — Choose **Host Match → NEXO → Create Lobby**. Press **F1** in the lobby, select **Copy Room Link** and send it privately. Start when a guest joins.
- **Guest** — Copy the invitation, then choose **Join by Link → Paste Link**. Enter the room password if prompted. Wait for the roster and choose **Join Match** when the host starts.

| F1 · Host | Join by Link · Guest |
| :---: | :---: |
| [![Copy a hidden room link and set its lifetime](docs/media/v130/nexo-p2p-bridge-room.png)](docs/media/v130/nexo-p2p-bridge-room.png) | [![Paste the invitation once](docs/media/v130/nexo-p2p-bridge-join.png)](docs/media/v130/nexo-p2p-bridge-join.png) |

**Privacy** · Automatic mode contacts itty.ws and can use Cloudflare STUN and a temporary router port. The bridge can see connection metadata and has [service limits](https://ittysockets.com/terms). Keep the link private. [Connection options](docs/play.md#network-options-and-privacy)

[Room links and connection help](docs/play.md#nexo-online-p2p) · [Online screenshots](docs/gallery.md) · [Test coverage](docs/validation-1.3.1.md#nexo-online-p2p)

## Play on a local network

Use **1.3.1 on every PC**. In Multiplayer, open **Local → LAN Party**. In Zombies, choose **LAN Party** on the TV. One player selects **Create Match** and sets the map and privacy. Everyone else uses **Find Match** or **Join by IP**. Set a unique password if the network is shared with others.

| Multiplayer · Nuketown | Zombies · Kino der Toten |
| :---: | :---: |
| [![Multiplayer guest back in the LAN lobby with the host and two of 18 seats occupied](docs/media/v130/mp-return.png)](docs/media/v130/mp-return.png) | [![Zombies guest back in the LAN lobby with the host and two of four seats occupied](docs/media/v130/zm-return.png)](docs/media/v130/zm-return.png) |

LAN Party supports up to **18 players in Multiplayer** and **four in Zombies**, with up to four local views on the host PC. The roster shows who is hosting and who has entered the match. Multiplayer guests can set up classes and killstreaks before selecting **Join Match**. A late Zombies guest may spectate until the next round. [Host and guest guide](docs/lan-party.md) · [Screenshots](docs/gallery-1.3.0.md#lan-party) · [Guía en español](docs/guia-1.3.1.md)

## Install in your language

The offline installer starts in your Windows display language when supported. Use the selector in the upper right to switch between [14 languages](docs/languages.md). Your game language and saves stay as they are.

[![Nexo BO1 installer with the language selector, game path and backup controls](docs/media/installer.webp)](docs/languages.md)

## Start a local match

1. Run the installer, select the main game executable and check the proposed destination. Choose **Install Nexo** and confirm.
2. Start Nexo using the table below. Open **Multiplayer → Split Screen** or **Zombies → Split Screen**.
3. Each guest presses **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo and chooses a different local profile.
4. Choose a map and select **Start Match**.

| Where the game is installed | How to start Nexo |
| --- | --- |
| Steam library | Run `NexoBO1.exe` in the game directory. Steam still launches the original game. |
| Other compatible PC installation | Use your usual shortcut. Nexo backs up the selected executable and replaces it under the same name. |

**Did an older patch replace your Steam executable?** [Restore the original before upgrading](docs/install.md#steam-libraries).

[![Multiplayer and Zombies lobbies with separate controller prompts](docs/media/join.webp)](docs/play.md#join-and-choose-profiles)

## Aim independently

Each camera uses its own weapon and aiming state. Player 1 can raise a sight while the other players keep their field of view. Shadow and lighting calculations now account for guest viewpoints. [Compare the four views](docs/gallery-1.2.9.md#individual-cameras).

[![Aiming with different local players on Nuketown](docs/media/aim129.webp)](docs/gallery-1.2.9.md#individual-cameras)

## Choose where each player sees and hears the game

Set Windows to **Extend**. During the match, pause with the controller you want to move. Open **Settings → Player Display** and select a screen. To hear that camera on the TV or headphones, select the playback device in **Player Audio** as well. Everyone starts on the Windows default audio device. [Controls and routing](docs/play.md#player-display-and-audio).

[![Player 2 selects a television and HDMI audio](docs/media/players.webp)](docs/gallery-1.1.0.md#player-outputs)

## Set up a team

In **Multiplayer → Split Screen → Edit Game Options → Bot Settings**, choose friendly and opposing bots. Guests can join Player 1 or choose a team. [Set up a bot match](docs/play.md#play-against-bots-in-multiplayer).

In **Zombies → Solo → AI Survivors**, bring one to three companions and choose a skill level from Recruit to Veteran. [How companions play](docs/solo-survivors.md).

[![AI Survivors settings and character names on Kino der Toten](docs/media/survivors.webp)](docs/gallery-1.1.0.md#zombies-solo)

## Controllers and keyboard

[Set up your controller](docs/controllers.md) · [Compare all 17 layouts](docs/gallery-1.2.9.md#xbox)

Before confirming seats, move between mouse, keyboard and gamepads. The lobby locks each device to its player. Back out to choose a different host device. **F1** opens the layout guide in Settings. **F2** opens Gamepad options.

| Nintendo · Switch 2 Pro | Steam Deck |
| :---: | :---: |
| [![Switch 2 Pro diagram with GL and GR](docs/media/v130/switchpro2.png)](docs/media/v130/switchpro2.png) | [![Steam Deck showing L4, R4, L5 and R5](docs/media/v130/steamdeck.png)](docs/media/v130/steamdeck.png) |

Choose **Stick Layout** or **Button Layout** to see live assignments. [Compare four stick presets and five button presets](docs/gallery-1.0.3.md#controller-layouts). In the F1 guide, switch among Xbox, PlayStation, Nintendo and Steam. Use **F3** to choose the prompts for your port and **F4** to restore automatic detection. Model detection, vibration and light bars depend on what the device and driver report. [See mappings and hardware limits](docs/play.md#controllers).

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
| NEXO P2P invitations and connection status | [Online guide](docs/play.md#nexo-online-p2p) · [Screenshots](docs/gallery.md) |
| Screenshots in all 14 languages | [Installer languages](docs/languages.md) |
| Installation, repair or removal | [Windows guide](docs/install.md) |
| Controls, profiles and pause rules | [Player guide](docs/play.md) |
| Real captures and controller comparisons | [Screenshot gallery](docs/gallery.md) |
| Compatibility and test coverage | [Release notes](docs/release-1.3.1.md) · [Test coverage](docs/validation-1.3.1.md) |
| Source, dependencies and build steps | [Developer guide](docs/build.md) |
| Authors, artwork and third-party notices | [Credits](docs/credits.md) |

When reporting a problem, hide room links, passwords, player names, network addresses and personal paths. [Report a reproducible issue](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose).

Code is distributed under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights. This community project is independent of Activision and Treyarch.
