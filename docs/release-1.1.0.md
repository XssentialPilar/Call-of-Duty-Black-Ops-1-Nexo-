[Nexo BO1](../README.md) / Release notes / 1.1.0

# Nexo BO1 1.1.0

Play a local match across multiple screens, use headphones and TV audio at the same time, or bring AI teammates into Zombies Solo. This update also restores guest HUD elements and gives Players 2–4 their own radar sweeps.

[Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.1.0/Nexo-BO1-1.1.0.exe) · [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.1.0/SHA256SUMS.txt) · [Installation and restore](install.md) · [28 screenshots](gallery-1.1.0.md) · [Changes since 1.0.4](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/compare/v1.0.4...v1.1.0)

[![Three players on the monitor and a fourth on the TV](media/second-screen.webp)](gallery-1.1.0.md#two-displays)

## Screens and sound

- **Player Display** lists active Windows displays, resolution, connection where available and current players. Open Settings from the player who wants to move, then press **F3 / RB / R1**. Use **Extend** in Windows. Each screen adjusts its layout as players move. A player left alone gets the whole screen.
- **Player Audio** opens with **F4 / LB / L1**. Everyone starts on the Windows default. The native Sound Device row now opens the same selector during split play. Pick the TV for both settings to move both picture and sound.
- Each playback device gets a stereo mix at 48 kHz. Personal cues follow their player. World sounds use the nearest listener assigned to that device. Players sharing speakers share one mix. Use separate devices for separate perspectives.
- The shooter hears their first-person sound. Remote gunfire, explosions, footsteps, reloads, melee and impacts use their position relative to the listener. Volume and high frequencies fall with distance. The mix also accounts for reflected sound.
- Left and right change the selected output's gain from 0% to 250%. Initial gain is 100% on the default device and 150% on additional devices. The game's ordinary volume sliders still affect all outputs.
- Routes last for the session. A disconnected display returns its players to the game window. A disconnected audio device returns its listeners to the default output. Shared Zombies results appear on every assigned screen. Multiplayer results stay in each player's view.
- The renderer handles a missing depth target during a display transition by skipping depth of field for the affected view.

## Local Multiplayer

- Choose **Edit Game Options → Bot Settings**. Set friendly and enemy counts, choose a difficulty and let local guests join P1 or choose their own side. Free-for-All uses a single bot count. Human players get seats first.
- **Create a Class** follows the local profile. Guests can open their own editor with **Y / Triangle**. One person edits at a time. Back saves the loadout. Automatic map changes carry the players, classes and bot setup into the next match.
- The lobby shows join prompts for available controllers and removes Server Settings from local play. Multiplayer and Zombies share list spacing and alignment. Multiplayer keeps its alternating translucent rows.
- Results now suppress the regular gameplay HUD in guest views. Local split-screen scoreboards hide ping and the private server footer.

[![Bot settings and character names in Zombies Solo](media/survivors.webp)](gallery-1.1.0.md#zombies-solo)

## Zombies

- **Solo → AI Survivors** offers an on/off switch, one to three companions and four skills shared with Multiplayer — Recruit, Regular, Hardened and Veteran. Dead Ops Arcade keeps its original rules.
- Companions can follow the leader, spread out, seek another target, evade threats and help downed teammates. They check aim, visibility and friendly players before firing. Melee decisions take account of range, ammunition, health and nearby enemies.
- Supported character models supply the companion names after spawn. Unknown models keep a numbered label. The initial assignment is silent.
- Revive text and progress use separate positions. The TV menu shows **ONLINE**, **SOLO** and **SPLIT SCREEN**. [Companion behavior and map limits](solo-survivors.md).

## Guest HUD and minimap

- Guest text survives empty host frames and scoreboard transitions. Fully transparent widgets are skipped. A guest reconnect preserves the layout already in use by the other players.
- Each guest updates the compass from their own server snapshots. The radar clock advances once per fresh snapshot and resets when the effect ends. Normal and fast Spy Plane sweeps and Blackbird can run independently of P1.
- Guest maps now process firing events, decoys and available entity updates for turrets, aircraft, dogs and TV-guided missiles. Shared counter-spy information is restricted to teammates. Coverage varies for effects that depend on client scripts. See the [radar tests](validation-1.1.0.md#guest-radar).

[![Four HUD artwork masters](media/hud-art.webp)](gallery-1.1.0.md#hud-artwork)

## Text, icons and controllers

- Double Points, Insta-Kill, Revive and Headshot have new SVG sources and transparent PNG textures. Eight numbered lobby badges cover both modes. The renderer filters the artwork at the target size using an edge pass inspired by SMAA.
- Eligible small HUD textures and font pages use a filtered 2× copy with mipmaps. Unrotated glyphs align to final pixel positions while retaining the game's advance widths. Rectangular font pages retain their proportions.
- The title and skip prompts follow the active input. The keyboard title has its own rendering path. Guest menu prompts respect the player's device.
- Weapon feedback separates left and right pulses. Weapon class, firing interval, fire mode and burst timing influence the response. Compatible DualSense devices can receive trigger effects. Offline aim slowdown receives a small adjustment after the game selects a target.

## Loading and cache

- Multiplayer can read smaller mip levels first for compatible compressed textures, then load full detail through the normal streaming path.
- The renderer requests early loads for selected explosion, blood, impact and particle textures. A bounded per-map history helps prioritize likely texture requests across visits. Cache reuse depends on the map, available memory and driver.

## Verification

Four-player Domination on Nuketown exercised guest radar, scoreboards, D-pad actions and the bot roster. Two-player Kino covered the guest HUD. Solo tests covered three Veteran companions on Kino. All 13 standalone programs passed on both x86 and x64. The installer passed 34 checks, including rollback and all 14 languages. [Measurements and limits](validation-1.1.0.md).

## Upgrade

Close the game and back up saves before installing. Use **Nexo-BO1-1.1.0.exe** to update the launcher and both modules together. The installer is unsigned. It requires an existing compatible PC installation of Call of Duty: Black Ops. [Verify the download](install.md#verify-the-download).

```text
6986d9793469d159440691aa347815d13dbc20edb89aca1c1bc52314f335fb18  Nexo-BO1-1.1.0.exe
```
