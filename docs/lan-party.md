[Nexo BO1](../README.md) / [Play](play.md) / LAN Party

# Play across a local network

> Download the updated 1.4.2 installer on every PC. Earlier 1.4.2 installations use an incompatible network protocol.

Install **NEXO BO1 1.4.2 on every PC**. Choose the same mode on all machines and make sure each installation has the [selected map](play.md#dlc-maps). In Multiplayer use **Local → LAN Party**. In Zombies select **LAN Party** on the TV.

[![Find Match in Multiplayer LAN Party](media/v141/lan-home.png)](gallery.md#lan-party)

## Host a match

1. Select **Create Match** and choose your display name. Connect extra controllers on the host PC before starting. Each local seat counts toward the room limit. Multiplayer has up to 18 slots and Zombies has four. The number of local cameras on one PC is limited to four.
2. Pick the map. In Multiplayer, choose the game mode and edit the available rules. In Zombies, a map that is unavailable for LAN play is marked in the selector.
3. Open **Party Privacy**. Select **Open** to list the room on the LAN or **Unlisted** to leave it out of Find Match. Set a password separately. Switch **Join in Progress** off to stop new players joining after the match starts. In Zombies, **Wait For** includes local players.
4. Select **Start Match** and keep the host running. If a guest is joining by address, give them the host's local IPv4 address and game port shown in the lobby in a private message.

## Join a match

Use **Find Match** and refresh the list. If the host chose Unlisted or discovery does not work, choose **Join by IP** and enter the address and port supplied by the host. Use the numeric keyboard for this field. **Done** confirms an edit. **Back** cancels it.

The game suggests your [primary profile name](play.md#saved-statistics) if you chose one. Accept it or type over the selection to use another name for this room. Enter the password if prompted. The roster shows the confirmed name and each player's status. If several players use NEXO, the host numbers them within that session. A number can change in a later match.

| What you see | What to do |
| --- | --- |
| Waiting for the host | Stay in the lobby while the host prepares the match. |
| Join Match · In Progress | Select **Join Match** when ready. Multiplayer guests can first change classes, killstreaks and rank display. Rank display is a presentation setting. |
| Spectating in Zombies | Stay connected. A late guest can enter as a spectator. The map and round determine the next spawn opportunity. |
| In Lobby | If the host kept the room open, wait for the next start or use **Back** to leave. |

### Play again with the same group

The host can end gameplay first. Leave the host game running and stay in the lobby. Guests return to the retained room and the roster updates to **In Lobby**. Once the group is back, the host selects **Start Match**. Guests select **Join Match** when available. Use **Back** from the lobby to leave the group. Closing the host application ends the session. [Verified cases](validation-1.3.0.md#lan-sessions).

## Enter names and passwords

Use the arrow keys or controller to move between keys. Choose **Keyboard language** to change layouts. Use Shift to change case and **ABC** to return to letters.

- **Room nickname.** Use up to 20 characters. Letters A–Z, digits, periods, hyphens, underscores and single spaces between words are allowed. Include at least one letter or digit. Select **- _** to reach the punctuation keys.
- **Password.** Use the symbol and accent keys for additional characters. Passwords are case sensitive and accept up to 1 MiB of input. Leave the field blank to host without a password. **Show** reveals the password and **Hide** masks it again. Only reveal it when other people cannot see your display.

## Privacy and connections

**Find Match** filters out rooms running a different [network release](../engine/overlay/src/client/bo1_network_version.h). **Join by IP** skips discovery and still requires an exact release and mode match. A version mismatch can appear as a missing room or a host that does not respond.

Local discovery uses IPv4 multicast on `239.255.42.55`, UDP port `47745`. The room label, version, map, mode, occupancy and game port are visible on the LAN. **Unlisted** hides the announcement. Anyone on the same subnet who knows the address can still request access. Use a unique password to restrict entry. Open rooms provide no identity guarantee, and a shared password only proves knowledge of that secret.

Each guest establishes a separate encrypted connection to the host, who processes the game data. Player aliases, Multiplayer playercards and gameplay travel over that channel. Network addresses, packet sizes and timing remain visible.

<details>
<summary>LAN protocol and limits in 1.4.2</summary>

The [LAN protocol](../engine/overlay/src/client/bo1_lan_protocol.h) checks release `0x01040208` in the 89-byte discovery announcement, the 120-byte `T5P1NXD6` handshake and every 509-byte room message. A roster reply contains a 20-byte header, the 89-byte announcement, 18 slots of 22 bytes each and the 4-byte release. Zombies uses at most four slots. Unused slots contain zeroes.

After J-PAKE and HKDF-SHA384 derive a per-connection key, the [DTLS adapter](../engine/overlay/src/client/bo1_dtls.cpp) requires [DTLS 1.3](https://www.rfc-editor.org/rfc/rfc9147.html) with ephemeral X25519 and `TLS_CHACHA20_POLY1305_SHA256`. A failed negotiation stops the join.

The initial LAN offer has a six-second deadline. Key exchange and DTLS share a separate 15-second deadline. The host allows up to four pending negotiations, up to three from one IP. The initial roster request can take up to 1.6 seconds. The roster refreshes every second and expires after 5.5 seconds. Established channels expire after more than 120 seconds of inactivity. Active matches have no session timer in this transport.

[Full LAN protocol notes in Spanish](seguridad-lan.md) · [Release compatibility tests](../tools/tests/lan_version.cpp)

</details>

| Problem | Check |
| --- | --- |
| The list is empty | Check the exact NEXO version, game mode and map availability on both PCs. Confirm the host started the match and both PCs share a subnet. Guest Wi-Fi can isolate devices. For an unlisted room, use Join by IP. |
| The address works but discovery does not | Check the private-network firewall permission for the game and local multicast support. Keep the firewall enabled. |
| The room rejects a join | Check the version, selected map, password, open slots and Join in Progress. Refresh the room before retrying. |
| The host has ended the session | Return to LAN Party and ask the host to start a new room. |

[View screenshots](gallery.md#lan-party) · [Controllers and local profiles](play.md) · [Guía en español](guia-1.4.2.md)
