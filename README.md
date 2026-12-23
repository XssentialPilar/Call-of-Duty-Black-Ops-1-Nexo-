# NEXO BO1 · Split-screen, LAN Party & Online P2P

**[Download 1.3.2 for Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.2/Nexo-BO1-1.3.2.exe)** · [Install & restore](docs/install.md) · [What’s new](docs/release-1.3.2.md) · [Gallery](docs/gallery.md) · [Guía en español](docs/guia-1.3.2.md)

Play **Call of Duty: Black Ops (2010)** with friends on one PC, across a local network or over the Internet. NEXO adds these options to **Multiplayer** and **Zombies**. Campaign stays single-player.

[![NEXO BO1 1.3.2 promotional artwork featuring split-screen, LAN Party and Online P2P](docs/media/v132/nexo-bo1-1.3.2.png)](docs/media/v132/nexo-bo1-1.3.2.png)

| Where you play | Multiplayer | Zombies | Start here |
| --- | :---: | :---: | --- |
| [Split-screen](#split-screen) on one PC | 2–4 | 2–4 | Split Screen |
| [LAN Party](#lan-party) on the same network | Up to 18 | Up to 4 | Create Match or Find Match |
| [Online P2P](#online-p2p) with a private link | Up to 18 | Up to 4 | Host Match or Join by Link |

## Install on Windows

You need your own PC copy of the game and the maps you plan to play. Close the game, back up your saves and [check the SHA-256](docs/install.md#verify-the-download) of the unsigned installer. Select the original game executable and choose **Install Nexo** on each PC.

- **Steam** — Start `NexoBO1.exe` in the game folder. Steam still launches the original game. [Upgrading an older Steam installation](docs/install.md#steam-libraries)
- **Other compatible installations** — Use your usual shortcut. The installer keeps a backup for [repair or restoration](docs/install.md#repair-or-restore).

## Split-screen

Open **Multiplayer → Split Screen** or **Zombies → Split Screen**. Each guest joins with a separate controller and picks a local profile. Press **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo. Choose a map and select **Start Match**.

[![Four players on Nuketown. Player 4 aims down sights while the other three keep their own field of view.](docs/media/v129/aim-four.webp)](docs/media/v129/aim-four.webp)

Each player has an independent camera, HUD and [saved statistics](docs/play.md#saved-statistics). You can [assign displays and audio devices](docs/play.md#player-display-and-audio) per player. Open your own menu while friends keep playing, or [pause together](docs/play.md#pause-and-return).

| LAN Party · Multiplayer | Online P2P · Zombies |
| :---: | :---: |
| [![Two players back in the Nuketown LAN lobby](docs/media/v130/mp-return.png)](docs/media/v130/mp-return.png) | [![Kino der Toten host and guest ready to play online](docs/media/v130/nexo-p2p-zm-lobby.png)](docs/media/v130/nexo-p2p-zm-lobby.png) |

## LAN Party

Choose **Multiplayer → Local → LAN Party** or **LAN Party** on the Zombies TV. The host selects **Create Match** and picks a map. Guests use **Find Match** or **Join by IP**. Local seats on the host PC count toward the room limit. Keep the host lobby open to [play another match with the same group](docs/lan-party.md#play-again-with-the-same-group).

## Online P2P

Choose the same mode on every PC and leave **Connection** on **Automatic**. A private NEXO room works without a Plutonium account.

1. The host opens **Online → Host Match → NEXO → Create Lobby**. Press **F1 → Copy Room Link** and share the link privately.
2. Each guest chooses **Online → Join by Link → Paste Link**. Enter the password if prompted.
3. Once a guest appears on the roster, the host can start. Guests select **Join Match**.

**New in 1.3.2** — NEXO measures each connection separately and can switch between direct P2P, [optional TURN](docs/play.md#optional-turn) and the itty.ws backup. Open **F1** in the lobby to see which routes are in use. The invitation timer only controls admission. [Privacy and service limits](docs/play.md#network-options-and-privacy) · [Connection help](docs/play.md#connection-status)

## More from NEXO

[17 controller layouts](docs/controllers.md) · [Multiplayer bots](docs/play.md#play-against-bots-in-multiplayer) · [AI Survivors in solo Zombies](docs/solo-survivors.md) · [Display and subtitles](docs/play.md#display-and-dialogue) · [14 installer languages](docs/languages.md)

[Player guide](docs/play.md) · [Test results](docs/validation-1.3.2.md) · [Build from source](docs/build.md) · [Credits](docs/credits.md) · [Report a bug](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)

NEXO is an unofficial Windows patch built on [OpenBLOPS-NX](https://github.com/HDErick/OpenBLOPS-NX), independent of Activision and Treyarch. Code is available under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights.
