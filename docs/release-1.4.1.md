[![NEXO BO1 1.4.1 · Split-screen, LAN Party and Online P2P on Windows](https://raw.githubusercontent.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/v1.4.1/docs/media/v141/nexo-1.4.1.svg)](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/gallery.md)

# NEXO BO1 1.4.1 · Split-screen performance, Campaign saves and player profiles

[**Download for Windows**](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.1/Nexo-BO1-1.4.1-AudioNativo.exe) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.1/SHA256SUMS.txt) · [Install or restore](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/install.md) · [Guía en español](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/guia-1.4.1.md)

**Update every PC to 1.4.1.** Start a new lobby and share a fresh invitation. LAN discovery, joining by IP and private Online rooms require the same release and game mode.

## What changed

- **Split-screen and map changes.** All local views share a texture queue, and the game checks visibility separately for each camera. Fixed a crash when a second camera requested lighting for a map model during loading. In [four-player tests on Nuketown and Kino der Toten](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/validacion-1.4.1-carga.md#pantalla-dividida), loading took a few extra seconds and fewer frames exceeded 50 ms during play. Results vary by PC and map.
- **Campaign.** Fixed a black screen after **Resume Game** when a checkpoint restored an old session ID. [Tests on Vorkuta](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/validacion-1.4.1-perfil.md) covered two checkpoints and recovery from the backup.
- **Player names.** A temporary profile name stays with you across modes until you quit. When joining by link, the game now uses your chosen primary alias by default if available. Before pasting, open **More options → Player name** to select **NEXO** for a numbered name or **Ask when joining** to enter another one.
- **Languages and the HUD.** First launch checks Windows preferences for each installed track and respects saved choices. The on-screen keyboard offers 14 layouts. Translated labels have more room around Multiplayer XP bars. The revive marker and the Host Match and Join by Link hints follow the game text language. Revive messages include the other player's name when available.

**AudioNativo** is the full Windows installer. This release uses the game's native XAudio2 output. You can still [assign separate playback devices to local players](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#player-display-and-audio).

## Three ways to play

| Mode | Multiplayer | Zombies | How to start |
| --- | :---: | :---: | --- |
| [Split-screen](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#join-and-choose-profiles) | 2–4 | 2–4 | Open Split Screen. Each guest joins with a controller. |
| [LAN Party](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/lan-party.md) | Up to 18 | Up to 4 | Create a match or find one on your network. |
| [Online P2P](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#nexo-online-p2p) | Up to 18 | Up to 4 | Host Match and copy the room link with F1. Guests choose Join by Link. |

The limits include the host. Everyone needs a working PC copy of Black Ops (2010) and the selected map. Campaign stays single-player. Multiplayer hosts can [add bots](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#play-against-bots-in-multiplayer) in LAN and private Online matches. Human players have priority.

| Split-screen · Nuketown | Multiplayer · Playercard and XP |
| :---: | :---: |
| [![Four local players on Nuketown](https://raw.githubusercontent.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/v1.4.1/docs/media/v141/nuketown-four.png)](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/media/v141/nuketown-four.png) | [![Multiplayer Playercard showing the XP needed for rank 18](https://raw.githubusercontent.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/v1.4.1/docs/media/v141/playercard.png)](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/media/v141/playercard.png) |

## Set up your game

- Choose any of the [13 optional translations](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/languages.md) in **Game languages** during installation. In **Settings → Language**, mix menu text, subtitles and installed voices.
- **Settings → Player** shows Multiplayer rank, COD Points and XP alongside local records. **Unlock All** starts off. [Profile and reward limits](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#multiplayer-unlocks-and-face-paint).
- **Automatic** can connect directly, revealing your IP to the other endpoint. For **Bridge Only**, choose that route on both PCs before creating a room. The bridge sees network metadata and must remain available. [Privacy and route options](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/play.md#network-options-and-privacy).
- Replacing a link cancels pending joins through the old link. Confirmed players can continue after an invitation expires. A room password adds a separate access check.

## Before updating

Close the game and [back up your profile](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/install.md#updating-from-an-earlier-release). Keep your current Windows account for protected saves. The installer is unsigned, so [verify its checksum](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/install.md#verify-the-download) before running it.

**SHA-256 for `Nexo-BO1-1.4.1-AudioNativo.exe`**

`3bf83772f15b6f579f9b775b9e5eef2a39e5905425b4c1e8e8342b85bf56e5a5`

[Local checks and limitations](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/validacion-1.4.1.md) · [Screenshots](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/gallery.md) · [Build from source](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/build.md) · [Credits](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.4.1/docs/credits.md)
