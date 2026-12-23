[Nexo BO1](../README.md) / [Play](play.md) / LAN Party

# Play across a local network

Install **Nexo 1.3.2 on every PC**. Choose the same mode on all machines and make sure each installation has the selected map. In Multiplayer use **Local → LAN Party**. In Zombies select **LAN Party** on the TV.

[![Guest lobby after returning from a match](media/v130/mp-return.png)](gallery-1.3.0.md#lan-party)

## Host a match

1. Select **Create Match** and choose your display name. Connect extra controllers on the host PC before starting. Each local seat counts toward the room limit. Multiplayer has up to 18 slots and Zombies has four. The number of local cameras on one PC is limited to four.
2. Pick the map. In Multiplayer, choose the game mode and edit the available rules. In Zombies, a map that is unavailable for LAN play is marked in the selector.
3. Open **Party Privacy**. Select **Open** to list the room on the LAN or **Unlisted** to leave it out of Find Match. Set a password separately. Switch **Join in Progress** off to stop new players joining after the match starts. In Zombies, **Wait For** includes local players.
4. Select **Start Match** and keep the host running. If a guest is joining by address, give them the host's local IPv4 address and game port shown in the lobby in a private message.

## Join a match

Use **Find Match** and refresh the list. If the host chose Unlisted or discovery does not work, choose **Join by IP** and enter the address and port supplied by the host. Use the numeric keyboard for this field. **Done** confirms an edit. **Back** cancels it.

The game asks for a name and, when required, the password. A status column identifies the host and shows the state reported for each seat. If several players use NEXO, the host numbers them within that session. A number can change in a later match.

| What you see | What to do |
| --- | --- |
| Waiting for the host | Stay in the lobby while the host prepares the match. |
| Join Match · In Progress | Select **Join Match** when ready. Multiplayer guests can first change classes, killstreaks and rank display. Rank display is a presentation setting. |
| Spectating in Zombies | Stay connected. A late guest can enter as a spectator. The map and round determine the next spawn opportunity. |
| In Lobby | If the host kept the room open, wait for the next start or use **Back** to leave. |

### Play again with the same group

The host can end gameplay first. Leave the host game running and stay in the lobby. Guests return to the retained room and the roster updates to **In Lobby**. Once the group is back, the host selects **Start Match**. Guests select **Join Match** when available. Use **Back** from the lobby to leave the group. Closing the host application ends the session. [Verified cases](validation-1.3.0.md#lan-sessions).

## Enter names and passwords

[![Name entry and symbol selection](media/keys129.webp)](gallery-1.2.9.md#keyboard)

Use the arrow keys or controller to move between keys. Use the shift key for case, **@#** for symbols, **ABC** for letters and the accent key for accented characters where permitted. Available keys depend on the field. A name can have up to 20 allowed characters. A password is case sensitive and can use up to 1 MiB of input. Leave it blank to allow entry without a password. **Show** reveals it and **Hide** masks it again. Only reveal a password when other people cannot see your display.

## Privacy and connections

Each guest connects to the host. Both protected and open rooms use DTLS 1.2 with AES-128-GCM for the established game channel. A shared password lets the parties confirm knowledge of a secret. An open room gives no identity guarantee. Use a unique password on a shared network. The host processes the game data.

Local discovery uses IPv4 multicast on UDP 47741. The listing includes a room label, map, mode, occupancy and game port. These are visible on the LAN. Player aliases and gameplay use the established channel. Unlisted hides the announcement, while the password controls admission. See the [LAN protocol notes in Spanish](seguridad-lan.md).

| Problem | Check |
| --- | --- |
| The list is empty | Check that the host started the match and both PCs are on the same local network. Guest Wi-Fi can isolate devices. Try Join by IP. |
| The address works but discovery does not | Check the private-network firewall permission for the game and local multicast support. Keep the firewall enabled. |
| The room rejects a join | Check the version, selected map, password, open slots and Join in Progress. Refresh the room before retrying. |
| The host has ended the session | Return to LAN Party and ask the host to start a new room. |

[View screenshots](gallery.md#lan-party) · [Controllers and local profiles](play.md) · [Guía en español](guia-1.3.2.md)
