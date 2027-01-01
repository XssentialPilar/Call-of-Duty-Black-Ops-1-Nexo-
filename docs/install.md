[Nexo BO1](../README.md) / Windows installation

# Install, repair or restore

**Start with a working installation of Call of Duty: Black Ops (2010) for Windows.** Launch it once and close it. Keep a separate backup of your saves, settings and any existing mods. If the original game already fails to start, repair it first.

## Before you install

- Windows 10 or 11 is recommended. The game requires Windows 7 SP1 or later with the updated DLL loader. On earlier systems with .NET 4, the installer can help locate a game and diagnose missing requirements. This does not establish game compatibility.
- The installer uses the .NET Framework 4 runtime. The game uses 32-bit Direct3D 9, DXGI and XInput. A 64-bit edition of Windows can run the 32-bit game.
- Use a local, writable folder with a short path. Avoid network shares, redirected folders and junctions. The installer checks both the game drive and the backup drive for available space.
- Keep the original `main` and `zone` folders, `main_shared` if present, `localization.txt` and the matching `binkw32.dll`. DLC requires its own installed files. A custom executable name alone is insufficient to establish compatibility.

## Updating from an earlier release

Download the current **1.4.2** installer on each PC, even if the installed copy also says 1.4.2. Choose **Repair** if the installer detects an existing installation. The updated Online links start with `nexo-bo1-1.4.2-s2://`. The installer checks the launcher, game modules, dependencies and selected language files. Mixing releases can prevent startup. If this happens after an installer update, close the game and run **Repair** with the same installer. Create a new lobby and send a fresh invitation. Older Online links and LAN rooms are incompatible, including when joining by IP.

Use `Nexo-BO1-1.4.2.exe` for both new installations and upgrades. The game uses XAudio2 and ignores external audio components left by earlier releases. You can still [choose a different Windows playback device for each local player](play.md#player-display-and-audio).

Before updating or restoring, close both modes and back up your Windows profile and the entire `%LOCALAPPDATA%\BO1 Local` folder.

| Keep | What it protects |
| --- | --- |
| `players` | Settings and progress. NEXO stores the [campaign checkpoint](play.md#campaign-checkpoints) in `campaign.nxs` and the previous copy in `campaign.nxs.bak` when available. |
| `profiles` and `mandos.ini` | [Local player records](play.md#saved-statistics), names and preferences. Keep both generations of the `.nxp` files and any legacy `.bin` files. |
| `demos` | [Local Multiplayer recordings](play.md#local-multiplayer-replays), if enabled. |

Windows protects the new campaign checkpoints and local statistics under the current user. A different Windows account or PC may be unable to open them. Restoring the program leaves these files in their current format.

## Verify the download

The two 1.4.2 builds share a filename. Check the [pinned SHA-256 and optional offline verifier](verify-1.4.2.md#english) to identify the 1.4.2-s2 installer or check an installation. Get the reference from the project directly, independently of the file being checked.

Download the [Windows installer](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.2/Nexo-BO1-1.4.2.exe) and [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.2/SHA256SUMS.txt) from the same release. Open PowerShell in your download folder and run the following command.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\Nexo-BO1-1.4.2.exe'
```

Compare the **Hash** value with the SHA-256 for `Nexo-BO1-1.4.2.exe` in `SHA256SUMS.txt`, ignoring letter case. If it differs, stop and download the installer again. The checksum detects changes to the file. It does not authenticate the publisher. The installer has no Authenticode signature. Keep Windows security checks enabled.

## Choose a language

Open the installer from outside the game directory. It reads your Windows display language on each launch. Change **Installer language** in the main window. Your game path and the current operation stay in place. The instructions below use the English button names.

[![NEXO BO1 installer with game selection and language options](media/v142/en.png)](media/v142/en.png)

[See all 14 languages and localized button names](languages.md). This setting only affects the installer. You can skip **TURN…** for split-screen, LAN and normal Online play. [Optional TURN setup and credential removal](play.md#optional-turn).

<a id="steam-libraries-in-103"></a>

## Steam libraries

Select the original `BlackOps.exe` in the game's `steamapps\common` directory. Steam keeps launching its original executables. Open `NexoBO1.exe` in that directory to use the patch. If an earlier patch already replaced the original, restore it with the prior installer or verify the game in Steam first. The installer stops if the separate launcher's name belongs to another file. Local play never grants Steam ownership.

| You want to play | Start here |
| --- | --- |
| Original Black Ops | Use your usual Steam entry. |
| NEXO modes | Open `NexoBO1.exe` beside `BlackOps.exe`. You can create a shortcut to this file. |

## Select the game

1. Wait for local detection to finish. If more than one copy appears, check the path in the list.
2. Select **Choose executable…** to browse for the main game file, usually `BlackOps.exe`. Double-click a drive or folder, or paste the complete path and select **Open**. Ctrl+O opens the native Windows file dialog. Its navigation follows the system language. **Search drives** starts a broader search. Use **Stop search** to end it early. Never select the MP executable, a server, the installer or an uninstaller.
3. Open **Game languages**, review the [optional packs](#choose-game-language-packs) and select **Apply selection**. Read the proposed changes. Select **Install Nexo** and verify the full destination in the confirmation dialog. Select **Confirm** only if it points to the right copy. **Cancel** is selected by default.
4. If `d3dx9_43.dll` is missing, the installer can run the included Microsoft DirectX setup. Windows may ask for permission. Let the operation finish.
5. **Verified** indicates that the expected files match. In a Steam library, open `NexoBO1.exe` from the game directory. Elsewhere, use your existing game shortcut. [Set up players](play.md) before starting a split-screen match.

## Choose game language packs

Choose the game directory first. Open **Game languages** and check the languages you want for menus and subtitles. Use **Clear selection** for just the base installation or **Select all** for all available translations. Select **Apply selection**, then check the destination and the number of optional packs before confirming the installation.

[![Select individual interface and subtitle packs](media/v142/en-packs.png)](media/v142/en-packs.png)

You can add or update packs later by reopening the installer and choosing the same game. Clearing a check mark leaves any files already installed in place. The installer gives original game text and subtitles priority separately. The number of files it needs varies with the selected packs and installed content.

On first launch, NEXO uses Windows language preferences to choose among installed tracks. Existing game language choices take priority. Open [Settings → Language](play.md#language) to change the three tracks separately. Changing the installer language alone leaves those choices intact.

## What changes

| Location | Contents |
| --- | --- |
| Selected executable | Nexo keeps the same launch filename outside Steam. A Steam library uses a separate launcher. |
| `<game>\NexoBO1` | Story and Multiplayer modules, input assets, the private language provider, selected files under `Languages`, notices and private dependencies. |
| `%LOCALAPPDATA%\BO1 Local` | User settings, local statistics, cache and diagnostics. Keep this folder when cleaning up. |
| `%LOCALAPPDATA%\Nexo BO1\Respaldos` | Recovery records and files for each executable path. Keep them until restoration is complete. |

The installer checks files before writing. Legacy DirectX installation, if required, is a separate system component. Restoring the game does not remove system components.

## Repair or restore

Close the game. Reopen the installer under the **same Windows account**, then select the **same path**. In a Steam library, select the original `BlackOps.exe` again.

- **Repair** rechecks the files and replaces missing or mismatched components. Back up any intentional modifications first.
- **Restore** restores the previous backed-up state for the selected executable. Check the path, confirm and wait for completion. An update or repair may have its own backup. If necessary, restore earlier states in order.
- **Close** closes the installer.

If restoration reports a changed file, preserve it separately before proceeding. Avoid moving or deleting the backup directory. If a platform update changed the game, use that platform's repair feature to recover original game files. Keep your profile backup.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| The installer opens in English | Change **Installer language**. English is the fallback for unsupported display languages. |
| A language is missing in the game | Check which track is missing. [Optional packs](languages.md#troubleshooting) provide text and subtitles. For voices, install the original dubbing in the same copy of Black Ops and let NEXO verify the files in the menu. |
| An add-on map is missing | Wait for the download to finish. Check that the map is installed in this copy of the game, then reopen the [map selector](play.md#dlc-maps). NEXO does not include DLC. |
| The game is missing from the list | Browse directly to the main executable. Make sure the content folders are local and complete. |
| An incompatible video library is reported | Repair the original PC game so its own 32-bit Bink library and videos match. Avoid third-party DLL download sites. |
| Access denied or file in use | Exit both game modes. Check folder permissions and whether another installation is running. |
| No second player appears | Connect a controller, open Split Screen and use the guest device to join. See [controller checks](play.md#controllers). |
| A profile or Campaign checkpoint fails to load | Record the mode, map, exact steps and version. Look in `%LOCALAPPDATA%\BO1 Local\Registros` for `emergencia-sp.log` (Campaign and Zombies) or `emergencia-mp.log` (Multiplayer). Remove personal paths, account names and IDs before sharing an excerpt. |

[Release notes](release-1.4.2.md) · [Back to the project](../README.md) · [Report a bug](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)
