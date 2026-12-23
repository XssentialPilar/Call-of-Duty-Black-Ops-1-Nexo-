[Nexo BO1](../README.md) / Player guide

# Play with NEXO Online P2P, LAN Party or split-screen

[NEXO Online P2P](#nexo-online-p2p) · [Set up LAN Party](lan-party.md) · [Saved statistics](#saved-statistics) · [Controller guide](#controllers) · [Guía en español](guia-1.3.2.md)

Start `NexoBO1.exe` in a Steam library or use your normal shortcut outside Steam. [Installation and upgrades](install.md).

| Mode | Local players | Where to start |
| --- | --- | --- |
| Campaign | 1 | Campaign |
| Multiplayer | 2–4 in split-screen | Multiplayer → Split Screen |
| Zombies | 2–4 in split-screen | Zombies → Split Screen |

For solo play, use the regular menu. Split Screen needs at least two seats. Each extra seat needs a separate controller.

Open [AI Survivors](solo-survivors.md) under **Zombies → Solo**. You can turn bots off or choose up to three companions and one of four skill levels.

### Title and results

Use any key on the keyboard, **A** on Xbox, or **Cross** on PlayStation. The title follows the active input. Select **Solo**, **Split Screen** or **LAN Party** on the Zombies television for local play. Removing the custom map entry leaves map files on disk.

Local split-screen scoreboards omit ping and the server footer. Zombies still shows points, kills, downs, revives and headshots. Network games keep their ping display.

## NEXO Online P2P

Open **Online** in Multiplayer or Zombies on every PC. Choose the same mode and version, and make sure everyone has the selected map. The host's PC runs the match. NEXO room links work independently of Plutonium. **OpenBLOPS** opens its own host settings.

### Host a room

1. Select **Host Match → NEXO → Create Lobby** and choose a name. You can wait here while friends connect.
2. Before inviting anyone, open **Party Privacy** if you want to set a room password or change **Join in Progress**.
3. Press **F1** in the lobby to open **Room Link**. Select **Copy Room Link** and send the same invitation privately to your group. You can copy it again without generating another one.
4. Once a guest appears in the lobby, choose **Start Match**. Multiplayer allows up to 18 players and Zombies up to four, including the host.

| Room Link · Host | Join by Link · Guest |
| :---: | :---: |
| [![F1 with the invitation hidden and inbound status visible](media/v130/nexo-p2p-bridge-room.png)](media/v130/nexo-p2p-bridge-room.png) | [![Paste Link in Zombies without a return link](media/v130/nexo-p2p-bridge-join.png)](media/v130/nexo-p2p-bridge-join.png) |

**Link Lifetime** offers one minute or **No expiry** while the room stays open. **Generate New Link** replaces the current invitation. Connected players stay in the room. If you plan to share a screenshot, use **Hide Link** first.

### Join a room

Copy the complete invitation. Select **Online → Join by Link → Paste Link**. You join as **NEXO** automatically, with a number assigned by the room. Enter the password only if prompted. To use your own name, select **More options → Player name → Ask when joining** before pasting. The shared link does not require a reply. Wait for the roster, then choose **Join Match** when the host starts. If the host ends the match and stays in the lobby, wait there for the next start. Use **Back** from the lobby to leave the group.

### Automatic connection with one room link

Install **1.3.2 on both ends** to enable automatic route changes. The host and guest first reach each other directly or through itty.ws. After admission, NEXO checks latency, jitter and packet loss independently for each connection. Two friends can share one link and take different routes. Switching routes preserves the encrypted session when a working alternative exists.

**NEXO sets no playtime cap.** The one-minute timer limits new entries. Game rules, a host exit or a sustained loss of contact can end play.

Press **F1** in the host lobby. If you request a copy while the address is still being prepared, wait for **Copied** before switching windows. Switching away or copying something else cancels a pending copy.

| Host display | Meaning |
| --- | --- |
| P2P / TURN / itty.ws | Number of remote connections currently using each route. Two players sharing a guest PC may share one connection. |
| Checking route | Waiting for a fresh authenticated response. |
| Encrypted bridge available | This PC reached the service. Wait for a guest to appear on the roster. |
| Bridge unavailable. Trying direct. | The service could not be reached or declined the connection. Direct play may still work. |
| Private addresses only | Both PCs need a shared network. |
| Port changed | Generate a new link for incoming guests. |

### Optional TURN

**You can skip this step.** The default routes are direct P2P and the itty.ws backup. An authorized TURN service adds a UDP relay after the initial connection. One side can supply a relay. Both sides still need direct contact or itty.ws to join the room.

1. Close the room. In the installer, choose **TURN…** and enter the provider's host and UDP port, TURN username and TURN password. Use a free service you have permission to use. Keep provider API tokens out of this form.
2. Save the settings and create a new room in **Automatic**. The invitation works the same way. A saved credential does not prove the relay is reachable. Check **F1** after a guest joins.
3. To clear the saved access for this Windows user, open **TURN… → Remove access** and reopen the room. Do this separately if you restore the game.

[![Optional TURN settings in the Windows installer](media/v132/en-turn.png)](media/v132/en-turn.png)

The installer stores the credential in Windows Credential Manager on this PC. NEXO never embeds it in a room link. The installer includes no provider account or subscription. Credentials can expire and providers can limit traffic. A host with a private Turnix Free project can also use the [optional provisioning tool](turn.md).

### If movement stutters

Check the route counts in **F1** and compare the ping on the same map before and after the change. A switch can cause a short gap. If all routes fail, the player can disconnect. Try switching hosts. Include the game mode, player count and route counts in any report. Hide invitations, usernames, credentials and addresses.

### Network options and privacy

Open **More options → Connection** before creating a room or pasting a link.

- **Automatic** can use a configured TURN server and opens the bridge even when the game eventually uses a direct route. The host may request one temporary UDP port from the local router. Both PCs may query Cloudflare STUN to discover their public IP and port.
- **Direct + router** permits a temporary host port and skips itty.ws and STUN on this PC.
- **Local addresses** uses the PC's existing addresses. It skips the bridge, STUN and router requests.

NEXO requests a 120-second lease, renews it during the session and requests removal on exit. It leaves Windows Firewall and network drivers unchanged. If a temporary port changes, select **Generate New Link** for guests who have yet to join. Confirmed players keep their connections.

Network services can see the addresses that contact them. The bridge also sees a random room identifier, timing and traffic volume. Each guest and the host encrypt lobby and game traffic end to end with DTLS, including when using TURN or the bridge. NEXO encrypts messages before transmission. The bridge does not receive the invitation or password in plaintext. **Keep your link private.** It contains connection details and lets its holder request access. For extra protection, set a unique room password and send it separately.

itty.ws is a [free community service with usage limits](https://ittysockets.com/terms). See the [privacy policy](https://ittysockets.com/privacy). If there is no direct path and either PC cannot reach the bridge, the connection will fail.

### Connection status

The first attempt lasts up to **30 seconds**. If the host does not answer, one automatic retry can run for up to **90 seconds**. You can cancel either attempt. Time spent entering your details is separate. The connection timer does not extend the invitation's lifetime.

| Retrying | Room unavailable |
| :---: | :---: |
| [![Final connection attempt with Cancel available](media/v130/nexo-p2p-zm-retry.png)](media/v130/nexo-p2p-zm-retry.png) | [![Host closed the room and the guest can paste a new link](media/v130/nexo-p2p-mp-closed.png)](media/v130/nexo-p2p-mp-closed.png) |

If the host closed the room, ask for a new invitation. If you see no response, check the game mode, ask the host to confirm the link is still valid and try **Paste Link Again**. Network restrictions can prevent a direct connection even with a valid link. [Screenshots](gallery.md) · [What was tested](validation-1.3.2.md#nexo-online-p2p)

## Join and choose profiles

1. Connect the controllers. At the main menu, use the device you want for Player 1. You can switch between keyboard, mouse and controller before confirming the lobby.
2. Enter **Split Screen**. Check the numbered player list in Multiplayer or the **Local** panel in Zombies. Each guest presses **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo to join. Use **B**, **Circle** or Nintendo **A** respectively to leave.
3. Choose a profile using **Tab**, **X** on Xbox or **Square** on PlayStation. Profiles in use are skipped. Nexo has eight local profile slots. At most four are active at once.
4. The host chooses **Change Map** or other available match options, then **Start Match**. If a device drops out, reconnect it before starting. To change the host device, back out of the lobby first.

[![Two real lobbies with the local player list](media/join.webp)](gallery.md#lobbies)

Two players share the screen horizontally, with Player 1 on top. Three players get one wide view above two smaller views. Four players get a 2 × 2 grid. Each view has its own HUD and input prompts.

### Saved statistics

Use the same local profile slot each time. Multiplayer and Zombies keep separate session counts, best score, kills, assists and deaths as reported by the game. A single player on a LAN client uses the primary profile on that PC. A temporary room nickname does not transfer progress to other PCs.

Windows protects new saves under the current user. The game alternates two generations, verifies writes and loads the most recent valid copy. It can read legacy profiles without deleting them. If both protected files are unreadable, it stops writing to preserve them. A sudden interruption can lose progress since the last checkpoint. [Backup guidance](install.md#updating-from-an-earlier-release).

### Play against bots in Multiplayer

1. Open **Multiplayer → Split Screen** and join with at least two players. The counter shows local players only.
2. Pick a map and mode. Open **Edit Game Options → Bot Settings**. The host can also adjust the match rules and playercard on the options page.
3. For two players against four bots, choose **Team Deathmatch**, set **Friendly Bots** to **0**, **Enemy Bots** to **4** and **Local Guests** to **Join P1**. Choose the difficulty.
4. Back out to the lobby and select **Start Match**. Player 1 chooses a team first. Guests join that team when opponents are enabled. Each player still selects their own class.

**Choose Team** lets guests play on either side. Friendly and enemy counts are relative to Player 1. Slots are reserved for the local players before adding bots. For **Free-for-All**, set a single bot count. Set the count to zero (both counts in team modes) for a match without bots. Private Match and Combat Training keep separate settings.

On a controller, **B / Circle** goes back. In the local lobby, a guest can press **Y / Triangle** to open **Create a Class** for the active profile. Only one player edits at a time. Back saves the loadouts. Choose the same profile to use them from a different seat. Automatic map rotation keeps the local players, classes and bot setup. Keyboard and mouse use the original text labels.

### Player Display and Audio

Set Windows to **Extend** before starting a match. Duplicate mode gives both screens the same desktop. Pause from the seat you want to move, then open **Settings**.

| Setting | Keyboard | Xbox | PlayStation |
| --- | --- | --- | --- |
| Player Display | F3 | RB | R1 |
| Player Audio | F4 | LB | L1 |
| Select and confirm | ↑ ↓ then Enter | D-pad then A | D-pad then Cross |
| Back | Esc | B | Circle |

**To send P2 to a TV**, select the TV in Player Display, then select its HDMI audio device in Player Audio. Check the player number and **CURRENT** on the chosen row. P1 now uses the whole original display if nobody else shares it. Players sharing a screen keep their local order. The game scales each output from the configured render resolution. A disconnected screen returns its players to the game window.

**To change the sound**, use Player Audio or the Sound Device row in Sound. Both open the same selector during local play. All players start on the Windows default. Use left and right to adjust the current output from 0% to 250% in ten-point steps. The default device starts at 100% and additional devices at 150%. The ordinary game volume sliders affect every output.

A device shared by several players has one volume and one mix. For each world sound the game uses the nearest listener on that device. For independent perspectives, use separate playback devices. Moving video and changing audio are independent choices for the session. If a playback device disconnects, its listeners return to the Windows default. Reconnect and select it again to switch back.

[See both selectors](gallery-1.1.0.md#player-outputs) · [Compare the monitor and TV](gallery-1.1.0.md#two-displays)

### Guest controls

Each guest can use their own four D-pad assignments. An action is available only when the mode and current game state allow it. With the default layout, hold the button below to see the scoreboard in your view. Release it to return to the HUD. Use D-pad up and down to scroll a long scoreboard.

| Controller | Scoreboard |
| --- | --- |
| Xbox 360 | Back |
| Xbox One or Series | View |
| DualShock 3 | Select |
| DualShock 4 | Share or click the touchpad |
| DualSense or DualSense Edge | Create or click the touchpad |
| Switch Pro, Switch 2 Pro, Joy-Con pairs, Wii U | Minus |
| Steam Deck and new Steam Controller | View |
| Original Steam Controller | Back |
| Other mapped controller | The button mapped to Back |

Touchpad clicks require a driver that exposes the click to SDL. Touching or swiping the surface does not open the scoreboard. A controller exposed as a virtual Xbox device follows its Xbox mapping.

[Compare guest scoreboards in Multiplayer and Zombies](gallery-1.0.4.md#guest-scoreboards).

## Pause and return

In local split screen, press **Esc** on the host keyboard or **Start / Menu / Options** on an assigned controller. Each player opens the game's pause menu in their own view. Other players can keep playing.

When all players have opened their menus, wait for the **GAME PAUSED** badge. It appears once the local server and client have both stopped. Returning to play from any seat resumes the match. Only Player 1 can restart a level or leave the match.

**Alt+F4** requests a coordinated shutdown, including the other mode when present. Let the game finish saving. Progress after the latest campaign checkpoint may be lost.

[See individual pause menus and a confirmed shared pause](gallery-1.0.4.md#pause-and-resume).

### Zombies results

A down affects the individual player. When the final survivor falls, the world turns monochrome for everyone and revive markers clear. HUD colors remain visible. The [results screen](gallery-1.0.4.md#zombies-matches-and-results) brings everyone together. Restarting restores the map colors.

## Controllers

[Model detection, manual prompts, button shortcuts and reconnection](controllers.md) · [Screenshots](gallery-1.3.0.md#controllers)

[Browse all 17 models](gallery-1.2.9.md#xbox). Nintendo uses **B** to select and **A** to go back. Use Joy-Con as a pair. A Wii U GamePad needs an adapter that presents it as a gamepad to Windows. Extra buttons and motion controls depend on driver support.

Open **Settings**. Use **F1**, **Y** or **Triangle** for **Controller Layout**. Use left and right, the D-pad or the wheel to browse. Previewing another model does not reassign a seat. Use **F2**, **X** on Xbox or **Square** to open **Gamepad** from Settings. Focus **Stick Layout** or **Button Layout** to see the active controller and its current assignments. Switching to the mouse keeps the last connected pad visible. Changing the layout updates the corresponding controls. Sensitivity, inversion and vibration are also available here.

[![Live Gamepad previews for buttons and sticks](media/controllers.webp)](gallery-1.0.3.md#controller-layouts)

The guide has separate views for Xbox 360, One and Series, DualShock 3, DualShock 4, DualShock 4 V2, DualSense and DualSense Edge. The Nintendo tab includes both Switch Pro generations, two paired Joy-Con layouts, Wii U Pro and Wii U GamePad via adapter. The Steam tab includes Steam Deck and both Steam Controller layouts. Within the guide, Tab changes brands, F2 shows extra buttons on the new layouts, F3 applies the layout to the current port, and F4 restores automatic detection. F5 toggles motion aiming on supported devices while viewing the active profile. Hold the left trigger to use it. A shared driver, adapter or input translation layer can hide the original model. The game uses the identity it receives. Generic mappings may show Xbox-style prompts.

- **Wrong icon or double input** — check whether Windows sees both a physical and a virtual device. Test with one input path and reconnect before opening the lobby.
- **No rumble or light** — check Vibration in Gamepad and whether the controller exposes the feature over its current connection. DualShock 4 and DualSense devices with RGB support use blue in menus, a player color during play, an amber pause indicator, a red flash on damage, a red pulse below 30% health and dim red at zero. The light turns off when the game loses focus and works independently of vibration. The guide image alone does not establish hardware support.
- **Unknown controller** — a compatible SDL mapping may help. Put a user mapping in `%LOCALAPPDATA%\BO1 Local\gamecontrollerdb.txt` and restart. Keep the bundled database intact.

## Display and dialogue

- **Settings → Graphics** controls resolution, aspect ratio, refresh rate, anti-aliasing and **Sync Every Frame**. Start with Auto aspect ratio. The chosen Hz value is a display target. Actual frame rate depends on the PC, the map, VSync and the number of views.
- **Alt+Enter** switches fullscreen and windowed modes. If four views are too demanding, reduce anti-aliasing or resolution first. The gallery's 8× setting was chosen for image quality.
- **Settings → Game** offers **Subtitles**, **Speaker Names** and **Skip Cinematics**. Keep subtitles enabled to see speaker names. Leave movie skipping off for the original opening.
- In supported menus, turn the wheel to move selection, left-click to choose and right-click to go back.

## Local data

Close the game before copying `%LOCALAPPDATA%\BO1 Local`. Keep a backup of the folder and Windows user profile. Protected statistics may be unreadable under a different Windows account or on another PC. The `players` directory contains mode-specific configs and `common.cfg` for shared preferences. `profiles` stores alternate generations of local Multiplayer and Zombies statistics. Local records are separate from Steam achievements.

To customize local names, edit the `[Profiles]` section in `%LOCALAPPDATA%\BO1 Local\mandos.ini` while the game is closed. Keep any other sections. Use unique names up to 16 characters using letters A–Z, digits, hyphens and underscores.

```ini
[Profiles]
P1=Alex
P2=Jamie
P3=Sam
P4=Riley
```

When launched from a supported, signed-in Steam app, Nexo can use the Steam display name for an uncustomized default profile. Guests do not become separate Steam accounts.

[Installation and help](install.md) · [Screenshots](gallery.md)
