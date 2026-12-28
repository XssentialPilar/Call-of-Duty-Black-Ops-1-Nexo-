# NEXO BO1 · Split-screen, LAN Party & Online P2P

**[Download 1.3.12 for Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12.exe)** · [Manual ZIP](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12-Manual.zip) · [Install & restore](docs/install.md) · [What’s new](docs/release-1.3.12.md) · [Gallery](docs/gallery.md) · [Guía en español](docs/guia-1.3.12.md)

Play **Call of Duty: Black Ops (2010)** with friends on one PC, across a local network or over the Internet. NEXO adds split-screen, LAN Party and private Online P2P rooms to Multiplayer and Zombies. Campaign stays single-player.

[![Four local players in a Nuketown LAN match with independent cameras, maps and ammunition counters](docs/media/v1312/nuketown-four.png)](docs/gallery.md#split-screen)

| Where you play | Multiplayer | Zombies | Start here |
| --- | :---: | :---: | --- |
| [Split-screen](#split-screen) on one PC | 2–4 | 2–4 | Split Screen |
| [LAN Party](#lan-party) on the same network | Up to 18 | Up to 4 | Create Match or Find Match |
| [Online P2P](#online-p2p) with a private link | Up to 18 | Up to 4 | Host Match or Join by Link |

**Updating?** Install **1.3.12 on every PC**. Create a new room and send a fresh invitation. Older LAN rooms and Online links are incompatible. [Back up your saves first](docs/install.md#updating-from-an-earlier-release).

## Install on Windows

You need your own working PC copy and the maps you plan to play. Close the game and [verify the download](docs/install.md#verify-the-download). Choose one installation method.

- **Installer** — Select the original `BlackOps.exe` and choose **Install NEXO**. In a Steam library, start `NexoBO1.exe` beside the original game. Elsewhere, use your usual shortcut. The installer keeps a [backup for restoration](docs/install.md#repair-or-restore).
- **[Manual ZIP](docs/install.md#manual-zip)** — Extract `NEXO-BO1.exe` and `NexoBO1\` into a clean game folder. Start `NEXO-BO1.exe`. Leave `BlackOps.exe` in place and keep this installation separate from the installer.

## Split-screen

Open **Split Screen** in Multiplayer or on the Zombies TV. Each guest joins with a separate controller and picks a local profile. Press **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo. Choose a map and select **Start Match**.

Each player has an independent camera, HUD and [saved statistics](docs/play.md#saved-statistics). You can [assign displays and audio devices](docs/play.md#player-display-and-audio) per player. Open your own menu while friends keep playing, or [pause together](docs/play.md#pause-and-return).

| Zombies · Three local views on Kino der Toten | Multiplayer · Bots in Free-for-All |
| :---: | :---: |
| [![Three local cameras and four player scores on Kino der Toten](docs/media/v1312/kino-three.png)](docs/media/v1312/kino-three.png) | [![Four bots and Hardened difficulty in the LAN host's menu](docs/media/v1312/ffa-bots.png)](docs/media/v1312/ffa-bots.png) |

## LAN Party

Choose **Multiplayer → Local → LAN Party** or **LAN Party** on the Zombies TV. The host selects **Create Match** and picks a map. Guests use **Find Match** or **Join by IP**. Local seats on the host PC count toward the room limit. Keep the host lobby open to [play another match with the same group](docs/lan-party.md#play-again-with-the-same-group).

| LAN Party · Zombies | Online P2P · Multiplayer |
| :---: | :---: |
| [![Guest waiting to join a three-player LAN room on Kino der Toten](docs/media/v1312/lan-kino.png)](docs/media/v1312/lan-kino.png) | [![Two players in a NEXO P2P room on Radiation](docs/media/v1312/online-lobby.png)](docs/media/v1312/online-lobby.png) |

## Online P2P

Open **Play** in Multiplayer or **Online** in Zombies. Choose the same mode on every PC and leave **Connection** on **Automatic**. A private NEXO room works without a Plutonium account.

1. The host opens **Host Match → Create Lobby**. Press **F1 → Copy Room Link** and share the link privately.
2. Each guest chooses **Join by Link → Paste Link**. Enter the password if prompted.
3. Once a guest appears on the roster, the host can start. Guests select **Join Match**.

NEXO checks each connection separately and can switch between direct P2P, [optional TURN](docs/play.md#optional-turn) and itty.ws. **F1** shows the routes in use. The invitation timer only controls admission. For **Bridge Only**, set **Settings → Player → Online Route** on both PCs before creating the room. This route requires the external bridge. [Privacy and service limits](docs/play.md#network-options-and-privacy) · [Connection help](docs/play.md#connection-status)

## New in 1.3.12

- **Campaign** checks the [last saved checkpoint and its backup](docs/play.md#campaign-checkpoints) under your Windows account.
- **Settings → Player** shows separate [Multiplayer and Zombies records](docs/play.md#saved-statistics) for each local profile. Multiplayer can also record and [replay the first player’s view](docs/play.md#local-multiplayer-replays) on each PC.
- **Playercard** keeps your chosen background on the full card. The [lobby](docs/media/v1312/online-lobby.png) and [scoreboard](docs/media/v1312/scoreboard.png) display ranks without custom backgrounds.
- **Multiplayer hosts** can add [bots in LAN and private Online rooms](docs/play.md#play-against-bots-in-multiplayer) through **Edit Game Options → Bot Settings**. Human players get priority.
- **Graphics** puts SMAA, sharpness, motion blur and strength in the [game’s settings](docs/gallery.md#graphics). **Controls → Controller Layout** lets each player [choose their button prompts](docs/controllers.md#change-prompts-for-one-port).

| Player · Local replays | Playercard · Saved emblem |
| :---: | :---: |
| [![Local Replays enabled in Player settings](docs/media/v1312/player-replays.png)](docs/media/v1312/player-replays.png) | [![A saved outlined emblem in My Playercard](docs/media/v1312/playercard.png)](docs/media/v1312/playercard.png) |

## Guides and support

[Player guide](docs/play.md) · [17 controller layouts](docs/controllers.md) · [AI Survivors in solo Zombies](docs/solo-survivors.md) · [Display and subtitles](docs/play.md#display-and-dialogue) · [14 installer languages](docs/languages.md)

[Test results](docs/validation-1.3.12.md) · [Build from source](docs/build.md) · [Credits](docs/credits.md) · [Report a bug](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)

NEXO is an unofficial Windows patch independent of Activision and Treyarch. See [engine credits and third-party notices](docs/credits.md). Code is available under [GPL-3.0](LICENSE). Game content, trademarks and third-party components retain their respective rights.
