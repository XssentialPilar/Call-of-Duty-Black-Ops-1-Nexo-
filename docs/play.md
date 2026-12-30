[Nexo BO1](../README.md) / Player guide

# Play with NEXO Online P2P, LAN Party or split-screen

[NEXO Online P2P](#nexo-online-p2p) · [Set up LAN Party](lan-party.md) · [DLC maps](#dlc-maps) · [Choose languages](#language) · [Saved statistics](#saved-statistics) · [Controller guide](#controllers) · [Guía en español](guia-1.4.2.md)

Start `NexoBO1.exe` in a Steam library or use your normal shortcut outside Steam. [Installation and upgrades](install.md).

**Use NEXO 1.4.2 on every PC.** LAN discovery filters out other releases, and joining by IP still checks the version. Online links from different releases are incompatible. After updating, create a new lobby and send a fresh link. [LAN security and version checks](lan-party.md)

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

## DLC maps

Every PC needs the selected map. NEXO checks the map files, any required patch, shared assets and the localized files for the language the engine loaded at startup. A translated interface can use maps from the original game language.

Leave the menu open while a download finishes. When verification succeeds, the map appears in the selector. If a Multiplayer map disappears while selected, check the new selection before starting. The browser filter returns to **All** when its map is removed.

If a map stays hidden, check the [installation path](install.md#select-the-game) and verify the files through your game platform. [Troubleshooting in Spanish](validacion-dlc-zombis.md).

## NEXO Online P2P

Open **Play** in Multiplayer or **Online** on the Zombies TV. Choose the same mode and version, and make sure everyone has the selected map. The host's PC runs the match. NEXO room links work independently of Plutonium.

**Host Match** opens the NEXO room setup directly. **Join by Link** opens the invitation screen. **Server Browser** opens the separate Plutonium profile options. Press **Back** to return to the game menu.

### Host a room

1. Select **Host Match → Create Lobby** and choose a name. You can wait here while friends connect.
2. Before inviting anyone, open **Party Privacy** if you want to set a room password or change **Join in Progress**.
3. Press **F1** in the lobby to open **Room Link**. Select **Copy Room Link** and send the same invitation privately to your group. You can copy it again without generating another one.
4. Once a guest appears in the lobby, choose **Start Match**. Multiplayer allows up to 18 players and Zombies up to four, including the host.

| Host Match · Host | Join by Link · Guest |
| :---: | :---: |
| [![Host Match in Multiplayer](media/v141/online-host.png)](media/v141/online-host.png) | [![Join by Link in Multiplayer](media/v141/online-join.png)](media/v141/online-join.png) |

**Link Lifetime** offers one minute or **No expiry** while the room stays open. **Generate New Link** replaces the current invitation. Players already admitted stay in the room. Pending guests using the old link need the replacement. If you plan to share a screenshot, use **Hide Link** first.

### Join a room

Open **Join by Link**. Before pasting a shared link, check **More options → Player name**. The game uses your chosen primary [profile alias](#saved-statistics) by default if available. Otherwise it uses **NEXO**, and the room assigns a number. You can choose **NEXO** even with an alias set, or select **Ask when joining** to type a different nickname.

Copy the complete invitation and select **Paste Link**. Enter the password only if prompted. The shared link does not require a reply. Wait for the roster, then choose **Join Match** when the host starts. If the host ends the match and stays in the lobby, wait there for the next start. Use **Back** from the lobby to leave the group.

### Automatic connection with one room link

The host and guest first reach each other directly or through itty.ws. After admission, NEXO checks latency, jitter and packet loss independently for each connection. Two friends can share one link and take different routes. Switching routes preserves the encrypted session when a working alternative exists.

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

[![Optional TURN settings in the Windows installer](media/v142/en-turn.png)](media/v142/en-turn.png)

The installer stores the credential in Windows Credential Manager on this PC. NEXO never embeds it in a room link. The installer includes no provider account or subscription. Credentials can expire and providers can limit traffic. A host with a private Turnix Free project can also use the [optional provisioning tool](turn.md).

### If movement stutters

Check the route counts in **F1** and compare the ping on the same map before and after the change. A switch can cause a short gap. If all routes fail, the player can disconnect. Try switching hosts. Include the game mode, player count and route counts in any report. Hide invitations, usernames, credentials and addresses.

### Network options and privacy

Open **Settings → Player → Online Route** before entering a room. **Automatic** is the default for new profiles. It allows direct connections. NEXO keeps the route preference you previously saved. A direct peer can see the network address it connects to.

For a private invitation without peer addresses, use **Bridge Only** on both PCs and create a fresh room link with this version. NEXO uses itty.ws for the session. The bridge sees network addresses and traffic metadata. If the bridge fails, this mode does not fall back to a direct connection. Relaying can increase latency. This choice is separate from LAN Party.

In **Automatic**, open **More options → Connection** before creating a room or pasting a link.

- **Automatic** can use a configured TURN server and opens the bridge even when the game eventually uses a direct route. The host may request one temporary UDP port from the local router. Both PCs may query Cloudflare STUN to discover their public IP and port.
- **Direct + router** permits a temporary host port and skips itty.ws and STUN on this PC.
- **Local addresses** uses the PC's existing addresses. It skips the bridge, STUN and router requests.

NEXO requests a 120-second lease, renews it during the session and requests removal on exit. It leaves Windows Firewall and network drivers unchanged. If a temporary port changes, select **Generate New Link** for guests who have yet to join. Confirmed players keep their connections.

Network services can see the addresses that contact them. The bridge also sees a random room identifier, timing and traffic volume. Each guest and the host encrypt lobby and game traffic end to end with DTLS, including when using TURN or the bridge. NEXO encrypts messages before transmission. The bridge does not receive the invitation or password in plaintext. **Keep your link private.** It contains connection details and lets its holder request access. For extra protection, set a unique room password and send it separately.

itty.ws is a [free community service with usage limits](https://ittysockets.com/terms). See the [privacy policy](https://ittysockets.com/privacy). If there is no direct path and either PC cannot reach the bridge, the connection will fail.

### Connection status

The white line counts down the current attempt. The message above it identifies the step in progress. Only a confirmed roster opens the lobby.

The first attempt lasts up to **30 seconds**. If the host does not answer, one automatic retry can run for up to **90 seconds**. You can cancel either attempt. Time spent entering your details is separate. The connection timer does not extend the invitation's lifetime.

| Host · Create a room | Guest · Name and connection |
| :---: | :---: |
| [![Options for creating a private room](media/v141/online-create.png)](media/v141/online-create.png) | [![Player name and connection options before joining](media/v141/online-options.png)](media/v141/online-options.png) |

If the host closed the room, ask for a new invitation. If you see no response, check that everyone has the same game mode and NEXO release, ask the host to confirm the link is still valid and try **Paste Link Again**. Network restrictions can prevent a direct connection even with a valid link. [Screenshots](gallery.md) · [What was tested](validacion-1.4.2.md)

## Join and choose profiles

1. Connect the controllers. At the main menu, use the device you want for Player 1. You can switch between keyboard, mouse and controller before confirming the lobby.
2. Enter **Split Screen**. Check the numbered player list in Multiplayer or the **Local** panel in Zombies. Each guest presses **A** on Xbox or Steam, **Cross** on PlayStation or **B** on Nintendo to join. Use **B**, **Circle** or Nintendo **A** respectively to leave.
3. Choose a profile using **Tab**, **X** on Xbox or **Square** on PlayStation. Profiles in use are skipped. Nexo has eight local profile slots. At most four are active at once.
4. The host chooses **Change Map** or other available match options, then **Start Match**. If a device drops out, reconnect it before starting. To change the host device, back out of the lobby first.

[![Zombies Split Screen lobby on Kino der Toten](media/v141/kino-lobby.png)](gallery.md#split-screen)

Two players share the screen horizontally, with Player 1 on top. Three players get one wide view above two smaller views. Four players get a 2 × 2 grid. Each view has its own HUD and input prompts.

### Saved statistics

Open **Settings → Player** before joining a room. The menu starts on your primary profile. Choose one of the eight local slots, set **Name Changes** to **Save on this PC** or **This Session**, then select **Edit Name**. Temporary names now carry across modes until you close the game. Use a unique name of 3–16 characters with letters A–Z, digits, hyphens and underscores. Include at least one letter or digit. Renaming a slot keeps its records.

LAN and Online can suggest the alias you chose for your primary profile. [Choose a different room nickname](#join-a-room) without changing the profile. The roster and match use the name confirmed at admission. A private session ID can change when you rejoin.

**Split-screen Host** picks the default local host slot. **Ask Every Time** shows a picker at local lobby entry. The choice in that picker applies once. The LAN and Online host keep their primary identity. This menu does not erase records, transfer them between slots or change the campaign save. The campaign information belongs to the Windows profile. A dash indicates missing data.

**NEXO Record** tracks matches, best score, kills, assists and deaths separately for Multiplayer and Zombies. Each split-screen player keeps the records of their chosen slot. Solo Zombies uses the host shown in the survivor list. Local Multiplayer and single-seat LAN or Online games use the primary profile on that PC.

The game reads each player's own score even during a killcam. A map rotation starts a new record. Round restarts within a match keep the running totals. Watching a replay earns no progress. These records let you review results after a match ends. You cannot resume a Multiplayer or Zombies match from them.

Windows protects new saves under the current user. The game alternates two generations, verifies writes and loads the most recent valid copy. It can read legacy profiles without deleting them. If both protected files are unreadable, it stops writing to preserve them. A sudden interruption can lose progress since the last checkpoint. [Backup guidance](install.md#updating-from-an-earlier-release).

### Multiplayer unlocks and face paint

**Multiplayer → Settings → Player → Unlock All** starts **Off**. Change it before entering a lobby. Turning it on gives local players access to equipment without raising rank, spending COD Points or recording permanent purchases. Turn it off to restore rank and purchase checks. The game falls back to starter equipment for unavailable items when preparing a match.

Split-screen players keep their own classes and match records. They share the primary account's MP rank and purchases on this PC. **Settings → Player** in MP shows this account's rank, COD Points and XP above the selected slot's records. The XP bars on the Playercard, in the Combat Record and on the After Action Report now leave room for translated labels and the next rank.

| Playercard · XP to next rank | Combat Record · Weapon accuracy |
| :---: | :---: |
| [![Rank 17 and the XP needed to reach rank 18](media/v141/playercard.png)](media/v141/playercard.png) | [![Weapon accuracy in the Multiplayer Combat Record](media/v141/combat-record.png)](media/v141/combat-record.png) |

For eligible LAN and private Online matches, the host evaluates supported challenge and reward events. NEXO checks the guest slot and connection when applying updates. Ordinary match records, purchases and challenges are separate. A final score alone does not establish that a particular challenge was completed. The local tests cover selected events and tiers. Full parity with every original online reward remains unverified.

Once **Create a Class → Face Paint** is available, hover over a row or use the arrow keys or D-pad to preview it. Confirm separately to equip or purchase the selected paint.

### Language

On [first launch](languages.md#first-launch), Windows language preferences help select each available track. To change a saved choice, leave the match and lobby. Open **Settings → Language**, highlight a row and use left or right to change it. **Original** identifies game files on your PC. **NEXO** identifies a translation pack. A row with only one available language has no arrows.

| Row | What changes |
| --- | --- |
| Voices | Dialogue audio from installed game voice banks. No voice files come with NEXO. |
| Game Text | Menus, settings and supported in-game text. Changes appear as the interface refreshes. |
| Subtitles | Dialogue text, including supported cinematics. Turn on **Settings → Game → Subtitles** to display it. |

NEXO checks newly installed voices in the background while you are in the menus. Changing subtitles during that check preserves your saved voice choice. If a DLC scenario lacks the selected voice set, it keeps the audio the game loaded at startup.

For example, keep English voices, choose Latin American Spanish for Game Text and French for Subtitles. Install the two [optional packs](languages.md#game-language-packs) first. Some audio or text already on screen may finish in the previous language. If the selected language is missing, check the [language guide](languages.md#troubleshooting).

The game writes the three choices together in `localization.txt` and keeps the first original as `localization.txt.nexo-original`. Keep both in your game folder. If saving fails, check that the file and folder are writable and close any editor holding the file open.

### Campaign checkpoints

Let the game finish saving at a checkpoint. On your next launch, choose **Campaign → Resume Game** under the same Windows account. The game checks `players\campaign.nxs` and can try `players\campaign.nxs.bak` if the latest checkpoint is unreadable. An older checkpoint cannot override later mission progress. Without a compatible checkpoint, the game can fall back to the start of the unlocked mission.

Windows Data Protection (DPAPI) protects both copies. [Back up the whole folder](install.md#updating-from-an-earlier-release) before starting a new campaign. Selecting a different NEXO player slot keeps the same campaign.

NEXO restores the mission and difficulty using your current profile name and active session. If a checkpoint left you on a black screen in an earlier release, back up both copies, update and try **Resume Game** again. If the problem persists, keep the backups and check the [diagnostic log](install.md#troubleshooting). [Vorkuta tests](validacion-1.4.1-perfil.md).

### Local Multiplayer replays

Open **Multiplayer → Settings → Player → Local Replays** before joining a lobby. Recording defaults to **On**. Each PC records the first local player's view in `%LOCALAPPDATA%\BO1 Local\demos`. The files are local to that PC and may contain player names. Keep them private. Zombies has no replay setting.

Recording checks for more than 1 GiB of free space and periodically checks a 256 MiB limit per file. A long match can outlast its recording. In the MP main menu, open the console and type `demo <name>`, replacing `<name>` with your own local filename without the `.dm_7` extension. Play only trusted files from your own session. A Nuketown recording reached the end and returned to the MP menu in the isolated test.

### Play against bots in Multiplayer

#### LAN and Online

1. Host a Multiplayer match through **LAN Party** or **Play → Host Match**. Choose the map and game mode.
2. In the lobby, open **Edit Game Options → Bot Settings**. The host controls this menu. Choose **Friendly Bots**, **Enemy Bots** and **Difficulty**. Free-for-All uses a single count.
3. Return to the lobby. In Online, wait for at least one other human player. Select **Start Match**.

Bots are off by default. At launch, the host reserves human seats before filling the remaining slots, up to 18 participants and nine per team. A solo LAN host keeps at least one place open for a guest. Online still requires a human guest. Set the counts to zero to play without bots. Network settings are separate from split-screen and Combat Training. Zombies companions remain a Solo feature.

#### Local split-screen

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

**To change the sound**, use Player Audio or the Sound Device row in Sound. Both open the same selector during local play. This release uses native XAudio2 playback. All players start on the Windows default. Use left and right to adjust the current output from 0% to 250% in ten-point steps. Every output starts at 100%. The ordinary game volume sliders affect every output.

A device shared by several players has one volume and one mix. For each world sound the game uses the nearest listener on that device. For independent perspectives, use separate playback devices. Moving video and changing audio are independent choices for the session. If a playback device disconnects, its listeners return to the Windows default. Reconnect and select it again to switch back.

[Windows audio settings and channel limits (Spanish)](windows-audio.md)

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


## Pause and return

In local split screen, press **Esc** on the host keyboard or **Start / Menu / Options** on an assigned controller. Each player opens the game's pause menu in their own view. Other players can keep playing.

When all players have opened their menus, wait for the **GAME PAUSED** badge. It appears once the local server and client have both stopped. Returning to play from any seat resumes the match. Only Player 1 can restart a level or leave the match.

**Alt+F4** requests a coordinated shutdown, including the other mode when present. Let the game finish saving. Progress after the latest campaign checkpoint may be lost.


### Zombies results

A down affects the individual player. The revive marker follows **Settings → Language → Game Text**. Revive messages include the other player's name when available. When the final survivor falls, the world turns monochrome for everyone and revive markers clear. HUD colors remain visible. The results screen brings everyone together. Restarting restores the map colors.

## Graphics in split screen

Open **Settings → Graphics → Anti-Aliasing**. Choose a supported MSAA level or SMAA 1x, T2x, S2x or 4x. The two temporal modes expose **Sharpness**. SMAA replaces hardware MSAA for that selection. Adjust **Motion Blur** and **Blur Strength** separately, then select **Apply**. [Graphics menu screenshots](gallery.md#graphics).

Each main camera uses its own scene rectangle and history. The game draws the HUD afterward. For four players, a 1920 × 1200 display gives each view 960 × 600 pixels. Choose the native display resolution first. Fine lines can still shimmer at low resolutions.

The cameras share one queue for texture loading. The game uses available memory to load more textures before the first view and continues loading during play. This can add a few seconds at the start of a match. In [local four-player tests](validacion-1.4.1-carga.md#pantalla-dividida), Nuketown and Kino der Toten had fewer long frames during play. Stutters can still occur.

## Controllers

[Model detection, manual prompts, button shortcuts and reconnection](controllers.md) · [Screenshots](gallery.md#controllers)

[Browse all 17 models](controllers.md#first-connection). Nintendo uses **B** to select and **A** to go back. Use Joy-Con as a pair. A Wii U GamePad needs an adapter that presents it as a gamepad to Windows. Extra buttons and motion controls depend on driver support.

Open the options menu and switch to the **Controls** tab. Choose **Gamepad** to change sensitivity, vibration, inversion, stick layout or button layout. Choose **Controller Layout** just below it to view your button prompts. Use the D-pad, arrow keys or wheel to browse.

Press a button on the controller you want to configure. Verify its port, then select **Manual** with Enter, F3 or the left trigger to use the displayed model. Select **Auto** with F4 or the right trigger to restore detection for that port. Browsing alone leaves the other players' prompts and bindings intact.

[![Gamepad settings in Spanish with Controller Layout immediately below Gamepad](media/v141/gamepad.png)](gallery.md#controllers)

The guide has separate views for Xbox 360, One and Series, DualShock 3, DualShock 4, DualShock 4 V2, DualSense and DualSense Edge. The Nintendo tab includes both Switch Pro generations, two paired Joy-Con layouts, Wii U Pro and Wii U GamePad via adapter. The Steam tab includes Steam Deck and both Steam Controller layouts. Within the guide, Tab changes brands, F2 shows extra buttons on the new layouts, F3 applies the layout to the current port, and F4 restores automatic detection. F5 toggles motion aiming on supported devices while viewing the active profile. Hold the left trigger to use it. A shared driver, adapter or input translation layer can hide the original model. The game uses the identity it receives. Generic mappings may show Xbox-style prompts.

- **Wrong icon or double input** — check whether Windows sees both a physical and a virtual device. Test with one input path and reconnect before opening the lobby.
- **No rumble or light** — check Vibration in Gamepad and whether the controller exposes the feature over its current connection. DualShock 4 and DualSense devices with RGB support use blue in menus, a player color during play, an amber pause indicator, a red flash on damage, a red pulse below 30% health and dim red at zero. The light turns off when the game loses focus and works independently of vibration. The guide image alone does not establish hardware support.
- **Unknown controller** — a compatible SDL mapping may help. Put a user mapping in `%LOCALAPPDATA%\BO1 Local\gamecontrollerdb.txt` and restart. Keep the bundled database intact.

## Display and dialogue

- **Settings → Graphics** controls resolution, aspect ratio, refresh rate, anti-aliasing and **Sync Every Frame**. Start with Auto aspect ratio. The chosen Hz value is a display target. Actual frame rate depends on the PC, the map, VSync and the number of views.
- **Alt+Enter** switches fullscreen and windowed modes. If four views are too demanding, reduce anti-aliasing or resolution first.
- **Settings → Game** offers **Subtitles**, **Speaker Names** and **Skip Cinematics**. Keep subtitles enabled to see speaker names. Leave movie skipping off for the original opening. To skip a fullscreen movie, press a key, a mouse button or a controller button. A map that is still loading must finish before play can resume.
- In supported menus, turn the wheel to move selection, left-click to choose and right-click to go back.

## Local data

Close the game before copying `%LOCALAPPDATA%\BO1 Local`. Keep a backup of the folder and Windows user profile. Protected statistics may be unreadable under a different Windows account or on another PC. The `players` directory contains mode-specific configs and `common.cfg` for shared preferences. `profiles` stores alternate generations of local Multiplayer and Zombies statistics. Local records are separate from Steam achievements.

To customize local names, edit the `[Profiles]` section in `%LOCALAPPDATA%\BO1 Local\mandos.ini` while the game is closed. Keep any other sections. Use unique names of 3–16 characters with letters A–Z, digits, hyphens and underscores. Include at least one letter or digit.

```ini
[Profiles]
P1=Alex
P2=Jamie
P3=Sam
P4=Riley
```

When launched from a supported, signed-in Steam app, Nexo can use the Steam display name for an uncustomized default profile. Guests do not become separate Steam accounts.

[Installation and help](install.md) · [Screenshots](gallery.md)
