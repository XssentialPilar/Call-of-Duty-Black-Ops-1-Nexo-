# NEXO BO1 1.3.1 · Online for Multiplayer and Zombies

**Online is live.** Create a private NEXO room, share one invitation and play with friends. Guests paste the link once. Your PC hosts the match. Automatic mode prefers a direct connection and can use an encrypted bridge when a router blocks incoming traffic.

[Download the Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.1/Nexo-BO1-1.3.1.exe) · [Verify the download](install.md#verify-the-download) · [Guía en español](guia-1.3.1.md)

## Start a match

1. Back up saves, close the game and install 1.3.1 on every PC. Use the same mode and map. You need your own copy of Black Ops for Windows.
2. The host selects **Online → Host Match → NEXO → Create Lobby**. Press **F1 → Copy Room Link** and share it privately.
3. Guests select **Online → Join by Link → Paste Link**. Enter the room password if prompted. When a guest appears in the roster, the host can start. Guests choose **Join Match**.

| Share a link | Join the room |
| :---: | :---: |
| ![Host with the invitation hidden](media/v130/nexo-p2p-bridge-room.png) | ![Paste Link in Zombies](media/v130/nexo-p2p-bridge-join.png) |

## What changed

- A room supports direct and bridged guests at the same time. Up to 18 players in Multiplayer or four in Zombies, including the host.
- The bridge sends updates more frequently and discards stale queued packets sooner. NEXO checks direct routes more often and waits for two fresh authenticated probes before switching back after a loss.
- **Active sessions have no NEXO playtime cap.** The one-minute timer applies to the invitation. Use **F1 → Link Lifetime → No expiry** to keep it valid while the room stays open. Expiring or replacing a link leaves connected guests in the room. Game rules still determine when each match ends.
- **Automatic** contacts itty.ws and may use Cloudflare STUN and a temporary router mapping. The bridge sees connection metadata. The game encrypts the traffic. Keep the link private. [Direct-only options and privacy](play.md#network-options-and-privacy)

Distance, congestion and the [bridge service limits](https://ittysockets.com/terms) can affect latency and availability. Closing the host ends the session. [Connection help](play.md#connection-status) · [Test results](validation-1.3.1.md)

The installer is unsigned. Compare its SHA-256 before opening it.

```text
0159684382baa3c9e224fa49a34959805f8d068390734513eceb3504766df464  Nexo-BO1-1.3.1.exe
```
