[NEXO BO1](../README.md) / [Screenshots](gallery.md) / [Guía en español](guia-1.3.12.md)

# NEXO BO1 1.3.12 · Split-screen, LAN Party and Online P2P

**[Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12.exe)** · [Manual ZIP](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12-Manual.zip) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/SHA256SUMS.txt) · [Installation and backups](install.md)

**Update every PC before playing together.** This release changes LAN discovery, admission and Online invitations. Create a new room and send a fresh link. Joining by IP still checks the game mode and NEXO version.

| Multiplayer · Four local cameras | Zombies · Three local cameras and a LAN guest |
| :---: | :---: |
| [![Four players in Nuketown](media/v1312/nuketown-four.png)](media/v1312/nuketown-four.png) | [![Three split-screen views on Kino der Toten](media/v1312/kino-three.png)](media/v1312/kino-three.png) |

## Saves, profiles and local replays

- **Campaign → Resume Game** checks the most recent saved checkpoint and its backup. Keep the Windows account and [back up the full data folder](install.md#updating-from-an-earlier-release). Recovery requires a checkpoint that reached disk.
- **Settings → Player** separates [Multiplayer and Zombies records](play.md#saved-statistics) for eight local profiles. Local Multiplayer and solo Zombies count. Choose the split-screen host and edit a name for the session or keep it on this PC.
- **Playercard** preserves the transparency inside emblem outlines. Your custom background stays on the card. The [lobby](media/v1312/online-lobby.png) and [scoreboard](media/v1312/scoreboard.png) show each player’s own rank without the card background.
- **Multiplayer → Settings → Player → Local Replays** records Player 1’s view on each PC by default. The HUD shows **REC**. Play your own files from the MP menu with `demo <name>`. [Playback, privacy and storage limits](play.md#local-multiplayer-replays).

## LAN and Online play

- In Multiplayer, use **Play → Host Match** or **Join by Link**. In Zombies, open **Online** on the TV. Copy the invitation from **F1 → Room Link** and share it privately. [Online P2P guide](play.md#nexo-online-p2p).
- **Automatic** evaluates routes per connection. **Bridge Only** keeps Online traffic on itty.ws. Choose it on both PCs before creating the link. If the bridge fails, that session has no direct fallback. [Network privacy and service limits](play.md#network-options-and-privacy).
- The Multiplayer host can now set bots in **Edit Game Options → Bot Settings** for [LAN Party](lan-party.md) and private Online rooms. Choose friendly and enemy counts in team modes or a single count in Free-for-All. Humans have priority within the 18-player limit. Online still requires a human guest.

| Multiplayer · Host Match | Teams · Bot Settings |
| :---: | :---: |
| [![Host Match and Join by Link in Play](media/v1312/online-host.png)](media/v1312/online-host.png) | [![Three enemy bots in a team match](media/v1312/bot-settings.png)](media/v1312/bot-settings.png) |

## Controls, graphics and stability

- In **Controls → Controller Layout**, preview 17 diagrams. Set the [button prompts for one controller](controllers.md#change-prompts-for-one-port) or return that port to automatic detection.
- **Graphics** includes SMAA in the anti-aliasing selector, sharpness for temporal modes and separate motion blur controls. Split-screen views maintain their own camera history. [See the settings](gallery.md#graphics).
- The engine rejects invalid collision geometry and clears collision state between maps. A four-player Nuketown-to-Radiation test completed without repeating the previous physics assertion. The source of the invalid coordinate remains unknown.
- The installer uses the Windows file picker and supports [14 languages](languages.md). The [manual ZIP](install.md#manual-zip) keeps `BlackOps.exe` intact and starts through `NEXO-BO1.exe`. Use only one installation method per copy.

## Package integrity

The launcher checks nine program files against embedded SHA-256 hashes. The installer validates the packaged resources before modifying the game folder. The manual ZIP contains the same game files and omits the setup program. Neither download has an Authenticode publisher signature. [Check the download](install.md#verify-the-download) before opening it.

## Verification

The [test report](validation-1.3.12.md) covers Campaign checkpoint recovery, local replay playback, Playercard, bots, split-screen cameras, connection checks and the installer. Multiple processes on one PC tested the Online session. These checks cannot predict latency or connectivity between different home networks.

[Player guide](play.md) · [Build from source](build.md) · [Credits and notices](credits.md)
