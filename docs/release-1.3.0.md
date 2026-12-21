# Nexo BO1 1.3.0

[Download the Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.0/Nexo-BO1-1.3.0.exe) · [Checksums](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.0/SHA256SUMS.txt) · [Guía en español](guia-1.3.0.md) · [Screenshot gallery](gallery-1.3.0.md)

## Play another match with the same group

In Multiplayer and Zombies, the host can end the match first and stay in the LAN lobby. Wait for the group to show **In Lobby**, then select **Start Match**. Guests can join the next game from the same room. **Back** in the lobby leaves the group. Keep the host game open.

Multiplayer supports up to **18 seats** and Zombies up to **four**. Local players count toward the limit. The roster separates host and guest roles from each player's current status. [Set up LAN Party](lan-party.md).

![Multiplayer guest back in the Nuketown lobby with the host](media/v130/mp-return.png)

## Check which controller is active

Open **Settings → F1**. The controller name and button guide now use the same device information. Identification takes account of hardware IDs, device names and SDL's reported physical type. Recognized virtual devices are labeled separately. Disconnecting a pad clears its old input state.

Use **Tab** to switch brands and **Left / Right** to browse 17 layouts across Xbox, PlayStation, Nintendo and Steam. If a driver hides the original model, choose the matching prompts with **F3**. **F4** restores automatic detection for that port. [Controller setup and limitations](controllers.md).

![DualSense Edge with its in-game button assignments](media/v130/edge.png)

![Steam Deck showing the four rear buttons](media/v130/steamdeck.png)

## Install or update

1. Back up your saves and close the game. Install the complete **1.3.0** package on every PC. The launcher and both game modules must match.
2. The installer is unsigned. [Verify its SHA-256](install.md#verify-the-download) before running it, then select the original `BlackOps.exe`. The installer includes 14 interface languages.
3. In a Steam library, start `NexoBO1.exe`. Outside Steam, use your normal game shortcut. Keep the same Windows account and local profile to retain your statistics.

`3d468366f80365e7adc48721d01fc8bf5fe2c250f9810916fce898150d2de9c7`

[Install, repair or restore](install.md) · [Player guide](play.md) · [Test results and limitations](validation-1.3.0.md)

The installer passed 34 checks and upgrades from 1.2.9 in isolated Steam and standalone installations. Both game modes completed a second match entry in two local game instances. Controller coverage used SDL virtual devices. Physical model recognition depends on what the driver exposes.
