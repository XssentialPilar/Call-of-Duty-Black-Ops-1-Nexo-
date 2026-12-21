[Nexo BO1](../README.md) / [Previous release](release-1.1.0.md)

# Nexo BO1 1.2.9

Bring local players into a LAN match on other PCs, set up a class before joining and aim independently in split-screen. This release collects the changes since 1.1.0 for Multiplayer and Zombies.

[Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.2.9/Nexo-BO1-1.2.9.exe) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.2.9/SHA256SUMS.txt) · [Installation and restore](install.md) · [45 screenshots](gallery-1.2.9.md) · [Guía en español](guia-1.2.9.md)

[![Guest controls and status in Multiplayer and Zombies](media/lan129.webp)](gallery-1.2.9.md#lan-party)

## LAN Party

- Open **Multiplayer → Local → LAN Party** or choose **LAN Party** on the Zombies TV. Select **Create Match** on the host and **Find Match** on each guest PC. Use **Join by IP** for an unlisted room or if local discovery is unavailable.
- Bring additional local controllers on the host PC. Up to four local views share the host. The lobby counts each seat toward the 16-player Multiplayer or four-player Zombies limit. The Zombies **Wait For** setting includes local seats.
- The host selects maps, Multiplayer modes and game rules. Unavailable Zombies maps are marked in the selector. The loading screen shows progress as game resources load.
- The host decides whether to list the room, whether guests can join a match in progress and whether to require a password. The established game channel uses DTLS 1.2 and AES-128-GCM. An open room has no identity guarantee. Use a unique password on a shared network.
- The guest lobby shows the host, player names and current status. Duplicate NEXO aliases receive distinct numbers within the session. In Multiplayer, guests can edit classes, killstreaks and rank display before selecting **Join Match**. Late Zombies guests may join as spectators.
- Returning from play can retain the room. Use **Back** in the lobby to leave. **Known limitation** — when the Multiplayer host exits gameplay before the guest, the guest may need to reopen LAN Party. Keep the host open until guests have returned. [Setup and troubleshooting](lan-party.md).

## Individual cameras

[![Players 2 and 3 aiming in separate Nuketown views](media/aim129.webp)](gallery-1.2.9.md#individual-cameras)

Aiming uses each player's weapon and aim transition. In our Nuketown test, each of the four cameras went from 65° to 50° when its player aimed. The starting M1911 on Kino kept 65° in all three views. The weapon determines the change.

Guest depth of field, menu blur and shading now follow the active view. Visibility, shadow and lighting work takes other cameras into account when Player 1 turns. Guest team and class selection can proceed independently. [Camera test details](validation-1.2.9.md#individual-views).

## Controllers and prompts

[![Steam Deck and Nintendo Switch 2 Pro in the layout guide](media/pads129.webp)](gallery-1.2.9.md#nintendo)

**Settings → Controller Layout** now has 17 views in four tabs. The nine additions cover both Switch Pro generations, two Joy-Con pairs, Wii U Pro, Wii U GamePad, Steam Deck and both Steam Controller layouts. Xbox and PlayStation retain their own tabs.

- Press **Tab** for another brand and use the arrows to browse. **F2** shows extra buttons where available. **F3** applies the prompts to the active port and **F4** returns to automatic detection.
- **F5** toggles motion aiming for supported controllers. Hold the left trigger to use it. Extra controls depend on the device, adapter and input driver. The Wii U GamePad needs a compatible adapter.
- Nintendo uses **B** to select and **A** to go back. Choosing a prompt set changes the icons for that port. It does not change how the driver identifies the controller.
- The additional prompt atlas has 288 tiles. Filtering and edge smoothing operate on the UI textures. [Controls and mappings](play.md#controllers).

## Text entry and saved statistics

[![Name entry and the symbol keyboard](media/keys129.webp)](gallery-1.2.9.md#keyboard)

Switch between letters, symbols and accents, edit at the cursor and use the field-specific numeric layout for addresses. The password starts masked. Use **Show** or **Hide** to change visibility. Passwords support up to 1 MiB. The editor blocks copying password contents.

Multiplayer and Zombies save statistics separately. A guest playing alone on another PC uses that PC's primary local profile. Split-screen players keep their assigned slots. Windows protects new records for the signed-in user. The game verifies writes and can recover the previous valid generation. Legacy files are preserved. [How saves work](play.md#saved-statistics).

## Verification

Tests exercised four local Multiplayer seats with a fifth player, three local Zombies seats with a fourth player and a late spectator on Kino. Both game processes ran on one Windows PC. Physical network conditions and every controller model remain unverified. The installer passed 34 checks. [Full results and limits](validation-1.2.9.md).

## Upgrade

Close the game, back up your saves and install **1.2.9 on all PCs**. Update the launcher and both modules together. Steam installations keep the original executable and use `NexoBO1.exe`. The unsigned installer requires a compatible PC installation of Call of Duty: Black Ops and your own maps. [Verify the download](install.md#verify-the-download).

```text
a7f861b6bc2fa3add909d15522109967e6c3b3b4c94fef7f3c55217006bcbe05  Nexo-BO1-1.2.9.exe
```
