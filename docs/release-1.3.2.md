# NEXO BO1 1.3.2 · Adaptive Online P2P, LAN Party and split-screen

**[Download the Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.2/Nexo-BO1-1.3.2.exe)** · [SHA-256](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.2/SHA256SUMS.txt) · [Installation and restore](install.md) · [Guía en español](guia-1.3.2.md)

**One invitation can now serve players on different routes.** In Multiplayer and Zombies, NEXO checks latency, jitter and packet loss separately for each guest. A guest can switch to a healthier connection while the rest of the group keeps playing in the same room.

[![NEXO BO1 1.3.2 promotional artwork featuring split-screen, LAN Party and Online P2P](media/v132/nexo-bo1-1.3.2.png)](media/v132/nexo-bo1-1.3.2.png)

## Play online

1. Install **1.3.2** on each PC and select the same game mode. Leave **Connection** on **Automatic**.
2. The host chooses **Online → Host Match → NEXO → Create Lobby** and shares **F1 → Copy Room Link** privately.
3. Guests use **Online → Join by Link → Paste Link**. The host can start once a guest appears on the roster.

| NEXO Online · Zombies | LAN Party · Multiplayer |
| :---: | :---: |
| [![Host and guest ready on Kino der Toten](media/v130/nexo-p2p-zm-lobby.png)](media/v130/nexo-p2p-zm-lobby.png) | [![Two players back in the Nuketown LAN lobby](media/v130/mp-return.png)](media/v130/mp-return.png) |

## What changed

- **Live route counts.** Open **F1** in the host lobby to see how many connections use direct P2P, TURN or itty.ws. NEXO checks for fresh authenticated replies before counting a route.
- **Recovery during play.** NEXO can briefly send the same encrypted data over both paths during a switch. The receiver discards duplicate records. A recovered route can take over without another invitation.
- **Optional TURN.** The installer can save a TURN relay credential for your Windows user. Skip this step to use P2P and the itty.ws backup. No Plutonium account or TURN subscription is required to start.
- **Windows stability.** Fixed a shutdown race that could close a UDP socket while its reader was still waiting, especially when many guests left together.

Joining still requires direct contact or itty.ws. TURN becomes available after authentication and requires authorized credentials on at least one side. Relay quotas, outages and network conditions can cause delays or disconnects. The one-minute timer controls entry only. [Privacy and connection options](play.md#network-options-and-privacy) · [Optional TURN](play.md#optional-turn) · [Test results and limits](validation-1.3.2.md)

## Play locally

Use **Split Screen** for two to four players on one PC. For several PCs on the same network, choose **LAN Party**. LAN and Online support up to 18 players in Multiplayer and four in Zombies, including the host. [Local profiles and controls](play.md#join-and-choose-profiles) · [LAN guide](lan-party.md) · [Gallery](gallery.md)

[![Four independent views on Nuketown with Player 4 aiming down sights](media/v129/aim-four.webp)](media/v129/aim-four.webp)

You need an existing Windows installation of Call of Duty: Black Ops (2010) and the selected maps. Back up saves, close the game and [verify the unsigned installer](install.md#verify-the-download) before running it.

```text
50631f7958c3b6c57f499477cb4b48c51f90d91cc5140e504d0d727df6892cd9  Nexo-BO1-1.3.2.exe
```
