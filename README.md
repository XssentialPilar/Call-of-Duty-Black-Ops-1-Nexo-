# NEXO BO1 · Split-screen, LAN Party & Online P2P

**[Download 1.4.2 for Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.2/Nexo-BO1-1.4.2.exe)** · [Verify files](docs/verify-1.4.2.md#english) · [Install & restore](docs/install.md) · [What’s new](docs/release-1.4.2.md) · [Gallery](docs/gallery.md) · [Guía en español](docs/guia-1.4.2.md)

[![NEXO BO1 1.4.2 · Split-screen, LAN Party and Online P2P on Windows](docs/media/v142/nexo-1.4.2.svg)](docs/media/v142/nexo-1.4.2.svg)

Play **Call of Duty: Black Ops (2010)** with friends on one PC, across a local network or over the Internet. NEXO adds split-screen, LAN Party and private Online P2P rooms to Multiplayer and Zombies. Campaign stays single-player.

| Where you play | Multiplayer | Zombies | Start here |
| --- | :---: | :---: | --- |
| [Split-screen](#split-screen) on one PC | 2–4 | 2–4 | Split Screen |
| [LAN Party](#lan-party) on the same network | Up to 18 | Up to 4 | Create Match or Find Match |
| [Online P2P](#online-p2p) with a private link | Up to 18 | Up to 4 | Host Match or Join by Link |

**Download and run the updated 1.4.2 installer on every PC**, even if you already have 1.4.2. Create a new room and send a fresh invitation. Earlier LAN rooms and Online links are incompatible. [Back up your saves first](docs/install.md#updating-from-an-earlier-release).

## New in 1.4.2

- **Network and Campaign fixes.** LAN and Online now use DTLS 1.3. Hosts can lock the room in **F1** and the game checks incoming commands. You can open collected **Intel** in Campaign again.
- **Installed maps appear as verification finishes.** The Zombies TV and Multiplayer lobby refresh while you browse. If a map disappears, the selector drops that entry and keeps the other playable maps.
- **More PC folder layouts work.** NEXO checks shared archives in `main_shared` and map files in the active language folder when the usual files are absent. It also recognizes supported repacks with the same game data.
- **Voice tracks have their own checks.** A partial DLC dub no longer hides a working base language. Your saved voice choice survives a temporary read error, even if you change the subtitles while it is unavailable.

| Zombies · Map selection | Moon · Four players ready |
| :---: | :---: |
| [![The eight Zombies DLC maps listed with Kino der Toten and Five](docs/media/v142/moon-picker.png)](docs/media/v142/moon-picker.png) | [![Four players in the split-screen lobby with Moon selected](docs/media/v142/moon-lobby.png)](docs/media/v142/moon-lobby.png) |

[Release notes](docs/release-1.4.2.md) · [Local tests and known limits](docs/validacion-1.4.2.md) · [Missing a map?](docs/validacion-dlc-zombis.md)

## Install on Windows

You need your own working PC copy and the maps you plan to play. Close the game and [verify the download](docs/install.md#verify-the-download).

Run `Nexo-BO1-1.4.2.exe`. Select the original `BlackOps.exe`, review the [13 optional language packs](docs/install.md#choose-game-language-packs) and choose **Install Nexo**. In a Steam library, start `NexoBO1.exe` beside the original game. Elsewhere, use your usual shortcut. The installer keeps a [backup for restoration](docs/install.md#repair-or-restore).

## Split-screen

Open **Split Screen** in Multiplayer or on the Zombies TV. Each guest joins with a separate controller and picks a local profile. Press **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo. Choose a map and select **Start Match**.

Each player has an independent camera, HUD and [saved statistics](docs/play.md#saved-statistics). You can [assign displays and audio devices](docs/play.md#player-display-and-audio) per player. Open your own menu while friends keep playing, or [pause together](docs/play.md#pause-and-return).

| Multiplayer · Stadium | Zombies · Moon |
| :---: | :---: |
| [![Four local views on Stadium after restoring a shared archive](docs/media/v142/stadium-four.png)](docs/media/v142/stadium-four.png) | [![Four players at Pack-a-Punch in the starting area on Moon](docs/media/v142/moon-four.png)](docs/media/v142/moon-four.png) |

## LAN Party

Choose **Multiplayer → Local → LAN Party** or **LAN Party** on the Zombies TV. The host selects **Create Match** and picks a map. Guests use **Find Match** or **Join by IP**. Local seats on the host PC count toward the room limit. Keep the host lobby open to [play another match with the same group](docs/lan-party.md#play-again-with-the-same-group).

| LAN Party · Find a match | Online P2P · Create a room |
| :---: | :---: |
| [![Multiplayer LAN Party menu](docs/media/v141/lan-home.png)](docs/media/v141/lan-home.png) | [![Options for hosting a private room](docs/media/v141/online-create.png)](docs/media/v141/online-create.png) |

## Online P2P

Open **Play** in Multiplayer or **Online** in Zombies. Choose the same mode on every PC. A private NEXO room works without a Plutonium account.

1. The host opens **Host Match → Create Lobby**. Press **F1 → Copy Room Link** and share the link privately.
2. Each guest opens **Join by Link**, checks [More options → Player name](docs/play.md#join-a-room) and chooses **Paste Link**. Enter the password if prompted.
3. Once a guest appears on the roster, the host can start. Guests select **Join Match**.

Online uses itty.ws to admit guests. **Automatic** can switch to direct P2P or [optional TURN](docs/play.md#optional-turn) after authentication. Direct connections share your IP with the other endpoint. To keep your address private from other players, choose **Settings → Player → Online Route → Private Route Only** before hosting or joining. **F1** shows the active routes. [Privacy and service limits](docs/play.md#network-options-and-privacy) · [Connection help](docs/play.md#connection-status)

## More ways to play

- Multiplayer hosts can set [friendly and enemy bots](docs/play.md#play-against-bots-in-multiplayer) for team games or a single count in Free-for-All. Human players get priority. In Zombies, [AI Survivors](docs/solo-survivors.md) join Solo games.
- Check your [rank, COD Points and XP](docs/play.md#multiplayer-unlocks-and-face-paint) in **Settings → Player** or [replay a local Multiplayer match](docs/play.md#local-multiplayer-replays).
- Set [controller prompts by port](docs/controllers.md#change-prompts-for-one-port) and adjust [anti-aliasing, sharpness and motion blur](docs/play.md#graphics-in-split-screen).

## Guides and support

[Player guide](docs/play.md) · [17 controller layouts](docs/controllers.md) · [AI Survivors in solo Zombies](docs/solo-survivors.md) · [Display and subtitles](docs/play.md#display-and-dialogue) · [Languages](docs/languages.md)

[Test procedures](docs/validation-player-language.md) · [Build from source](docs/build.md) · [Credits](docs/credits.md) · [Report a bug](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)

NEXO is an unofficial Windows patch independent of Activision and Treyarch. See [engine credits and third-party notices](docs/credits.md). Code is available under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights.
