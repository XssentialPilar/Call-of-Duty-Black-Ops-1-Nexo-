# NEXO BO1 · Split-screen, LAN Party & Online P2P

**[Download 1.4.1 for Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.1/Nexo-BO1-1.4.1-AudioNativo.exe)** · [Install & restore](docs/install.md) · [What’s new](docs/release-1.4.1.md) · [Gallery](docs/gallery.md) · [Guía en español](docs/guia-1.4.1.md)

[![NEXO BO1 1.4.1 · Split-screen, LAN Party and Online P2P on Windows](docs/media/v141/nexo-1.4.1.svg)](docs/media/v141/nexo-1.4.1.svg)

Play **Call of Duty: Black Ops (2010)** with friends on one PC, across a local network or over the Internet. NEXO adds split-screen, LAN Party and private Online P2P rooms to Multiplayer and Zombies. Campaign stays single-player.

| Where you play | Multiplayer | Zombies | Start here |
| --- | :---: | :---: | --- |
| [Split-screen](#split-screen) on one PC | 2–4 | 2–4 | Split Screen |
| [LAN Party](#lan-party) on the same network | Up to 18 | Up to 4 | Create Match or Find Match |
| [Online P2P](#online-p2p) with a private link | Up to 18 | Up to 4 | Host Match or Join by Link |

**Updating?** Install **1.4.1 on every PC**. Create a new room and send a fresh invitation. Older LAN rooms and Online links are incompatible. [Back up your saves first](docs/install.md#updating-from-an-earlier-release).

## New in 1.4.1

- **Smoother split-screen play.** Local cameras share a texture queue. Loading more textures before the first frame can take a few extra seconds, with fewer uploads during play in [four-player tests](docs/validacion-1.4.1-carga.md#pantalla-dividida).
- **Resume Campaign.** Fixed a black screen when loading a [checkpoint](docs/play.md#campaign-checkpoints) from a previous session, reproduced on Vorkuta.
- **Choose your name.** A [temporary profile name](docs/play.md#saved-statistics) now lasts across mode changes. Before pasting a room link, choose your alias, a numbered **NEXO** name or **Ask when joining**.
- **Read menus and progress in your language.** First launch matches installed tracks to Windows preferences. Long labels fit better around Multiplayer XP bars, and the revive marker follows the [game text language](docs/languages.md).

| Game text and subtitles · Multiplayer | Profiles and rank · Multiplayer |
| :---: | :---: |
| [![Latin American Spanish menus and subtitles with English voices](docs/media/v141/language-es-419.png)](docs/media/v141/language-es-419.png) | [![Multiplayer rank, local records and Local Replays enabled](docs/media/v141/player-es-419.png)](docs/media/v141/player-es-419.png) |

[Release notes](docs/release-1.4.1.md) · [Local tests and known limits](docs/validacion-1.4.1.md)

## Install on Windows

You need your own working PC copy and the maps you plan to play. Close the game and [verify the download](docs/install.md#verify-the-download).

The **AudioNativo** download is the full installer. It uses the game's native audio. Select the original `BlackOps.exe`, review the [13 optional language packs](docs/install.md#choose-game-language-packs) and choose **Install Nexo**. In a Steam library, start `NexoBO1.exe` beside the original game. Elsewhere, use your usual shortcut. The installer keeps a [backup for restoration](docs/install.md#repair-or-restore).

## Split-screen

Open **Split Screen** in Multiplayer or on the Zombies TV. Each guest joins with a separate controller and picks a local profile. Press **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo. Choose a map and select **Start Match**.

Each player has an independent camera, HUD and [saved statistics](docs/play.md#saved-statistics). You can [assign displays and audio devices](docs/play.md#player-display-and-audio) per player. Open your own menu while friends keep playing, or [pause together](docs/play.md#pause-and-return).

| Multiplayer · Four local views on Nuketown | Zombies · Four local views on Kino der Toten |
| :---: | :---: |
| [![Four local views on Nuketown with independent cameras and HUDs](docs/media/v141/nuketown-four.png)](docs/media/v141/nuketown-four.png) | [![Four local cameras on Kino der Toten](docs/media/v141/kino-four.png)](docs/media/v141/kino-four.png) |

## LAN Party

Choose **Multiplayer → Local → LAN Party** or **LAN Party** on the Zombies TV. The host selects **Create Match** and picks a map. Guests use **Find Match** or **Join by IP**. Local seats on the host PC count toward the room limit. Keep the host lobby open to [play another match with the same group](docs/lan-party.md#play-again-with-the-same-group).

| LAN Party · Find a match | Online P2P · Create a room |
| :---: | :---: |
| [![Multiplayer LAN Party menu](docs/media/v141/lan-home.png)](docs/media/v141/lan-home.png) | [![Options for hosting a private room](docs/media/v141/online-create.png)](docs/media/v141/online-create.png) |

## Online P2P

Open **Play** in Multiplayer or **Online** in Zombies. Choose the same mode on every PC and leave **Connection** on **Automatic**. A private NEXO room works without a Plutonium account.

1. The host opens **Host Match → Create Lobby**. Press **F1 → Copy Room Link** and share the link privately.
2. Each guest opens **Join by Link**, checks [More options → Player name](docs/play.md#join-a-room) and chooses **Paste Link**. Enter the password if prompted.
3. Once a guest appears on the roster, the host can start. Guests select **Join Match**.

NEXO checks each connection separately and can switch between direct P2P, [optional TURN](docs/play.md#optional-turn) and itty.ws. **F1** shows the routes in use. The invitation timer only controls admission. A direct connection can reveal your IP address to the other player. For **Bridge Only**, set **Settings → Player → Online Route** on both PCs before creating the room. This route requires the external bridge. [Privacy and service limits](docs/play.md#network-options-and-privacy) · [Connection help](docs/play.md#connection-status)

## More ways to play

- Multiplayer hosts can set [friendly and enemy bots](docs/play.md#play-against-bots-in-multiplayer) for team games or a single count in Free-for-All. Human players get priority. In Zombies, [AI Survivors](docs/solo-survivors.md) join Solo games.
- Check your [rank, COD Points and XP](docs/play.md#multiplayer-unlocks-and-face-paint) in **Settings → Player** or [replay a local Multiplayer match](docs/play.md#local-multiplayer-replays).
- Set [controller prompts by port](docs/controllers.md#change-prompts-for-one-port) and adjust [anti-aliasing, sharpness and motion blur](docs/play.md#graphics-in-split-screen).

## Guides and support

[Player guide](docs/play.md) · [17 controller layouts](docs/controllers.md) · [AI Survivors in solo Zombies](docs/solo-survivors.md) · [Display and subtitles](docs/play.md#display-and-dialogue) · [Languages](docs/languages.md)

[Test procedures](docs/validation-player-language.md) · [Build from source](docs/build.md) · [Credits](docs/credits.md) · [Report a bug](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)

NEXO is an unofficial Windows patch independent of Activision and Treyarch. See [engine credits and third-party notices](docs/credits.md). Code is available under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights.
