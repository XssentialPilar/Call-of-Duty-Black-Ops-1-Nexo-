[Nexo BO1](../README.md) / Player guide

# Play on one PC

Start `NexoBO1.exe` in a Steam library or use your normal shortcut outside Steam. [Installation and upgrades](install.md).

| Mode | Local players | Where to start |
| --- | --- | --- |
| Campaign | 1 | Campaign |
| Multiplayer | 2–4 in split-screen | Multiplayer → Split Screen |
| Zombies | 2–4 in split-screen | Zombies → Split Screen |

For solo play, use the regular menu. Split Screen needs at least two seats. Each extra seat needs a separate controller.

## Join and choose profiles

1. Connect the controllers. At the main menu, use the device you want for Player 1. You can switch between keyboard, mouse and controller before confirming the lobby.
2. Enter **Split Screen**. Check the **Local** panel. Each guest presses **A** or **Cross** on their own pad to join. A guest can use **B** or **Circle** to leave.
3. Choose a profile using **Tab**, **X** on Xbox or **Square** on PlayStation. Profiles in use are skipped. Nexo has eight local profile slots. At most four are active at once.
4. The host chooses **Change Map** or other available match options, then **Start Match**. If a device drops out, reconnect it before starting. To change the host device, back out of the lobby first.

[![Two real lobbies with the local player list](media/join.webp)](gallery.md#lobbies)

Two players share the screen horizontally, with Player 1 on top. Three players get one wide view above two smaller views. Four players get a 2 × 2 grid. Each view has its own HUD and input prompts.

### Guest controls

Each guest can use their own four D-pad assignments. An action is available only when the mode and current game state allow it. With the default layout, hold the button below to see the scoreboard in your view. Release it to return to the HUD. Use D-pad up and down to scroll a long scoreboard.

| Controller | Scoreboard |
| --- | --- |
| Xbox 360 | Back |
| Xbox One or Series | View |
| DualShock 3 | Select |
| DualShock 4 | Share or click the touchpad |
| DualSense or DualSense Edge | Create or click the touchpad |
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

Open **Settings**. Use **F1**, **Y** or **Triangle** for **Controller Layout**. Use left and right, the D-pad or the wheel to browse. Previewing another model does not reassign a seat. Use **F2**, **X** on Xbox or **Square** to open **Gamepad** from Settings. Focus **Stick Layout** or **Button Layout** to see the active controller and its current assignments. Switching to the mouse keeps the last connected pad visible. Changing the layout updates the corresponding controls. Sensitivity, inversion and vibration are also available here.

[![Live Gamepad previews for buttons and sticks](media/controllers.webp)](gallery-1.0.3.md#controller-layouts)

The guide has separate views for Xbox 360, One and Series, DualShock 3, DualShock 4, DualShock 4 V2, DualSense and DualSense Edge. A shared driver, adapter or input translation layer can hide the original model. The game uses the identity it receives. Generic mappings may show Xbox-style prompts.

- **Wrong icon or double input** — check whether Windows sees both a physical and a virtual device. Test with one input path and reconnect before opening the lobby.
- **No rumble or light** — check Vibration in Gamepad and whether the controller exposes the feature over its current connection. DualShock 4 and DualSense devices with RGB support use blue in menus, a player color during play, an amber pause indicator, a red flash on damage, a red pulse below 30% health and dim red at zero. The light turns off when the game loses focus and works independently of vibration. The guide image alone does not establish hardware support.
- **Unknown controller** — a compatible SDL mapping may help. Put a user mapping in `%LOCALAPPDATA%\BO1 Local\gamecontrollerdb.txt` and restart. Keep the bundled database intact.

## Display and dialogue

- **Settings → Graphics** controls resolution, aspect ratio, refresh rate, anti-aliasing and **Sync Every Frame**. Start with Auto aspect ratio. The chosen Hz value is a display target. Actual frame rate depends on the PC, the map, VSync and the number of views.
- **Alt+Enter** switches fullscreen and windowed modes. If four views are too demanding, reduce anti-aliasing or resolution first. The gallery's 8× setting was chosen for image quality.
- **Settings → Game** offers **Subtitles**, **Speaker Names** and **Skip Cinematics**. Keep subtitles enabled to see speaker names. Leave movie skipping off for the original opening.
- In supported menus, turn the wheel to move selection, left-click to choose and right-click to go back.

## Local data

Close the game before copying `%LOCALAPPDATA%\BO1 Local`. Preserve the whole folder when moving to another PC. The `players` directory contains mode-specific configs and `common.cfg` for shared preferences. `profiles` stores alternate generations of local Multiplayer and Zombies statistics. Local records are separate from Steam achievements.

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
