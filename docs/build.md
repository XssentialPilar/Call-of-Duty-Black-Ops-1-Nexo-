[Nexo BO1](../README.md) / Developer guide

# Build Nexo BO1 1.1.0

The release uses a **pinned upstream tree plus Nexo's changes**. The preparation step retrieves [OpenBLOPS-NX at f4231e4](https://github.com/HDErick/OpenBLOPS-NX/tree/f4231e41fcef1cb565462d90a49d83ef75195a62), applies the subsystem patches in filename order and copies the added source files. This keeps both the precise base and the local changes identifiable.

| Path | Purpose |
| --- | --- |
| [engine/changes](../engine/changes) | Unified changes to upstream files, grouped by subsystem. |
| [engine/overlay/src](../engine/overlay/src) | New native code, resource files and SDL headers. |
| [installer](../installer) | C# Windows Forms installer, manifest, icon, tests and payload builder. |
| [assets](../assets) | Controller diagrams, prompt atlas, gamepad mappings and notices. |
| [tools](../tools) | Source preparation, Win32 compilation and packaging. |
| [docs](.) | Guides, support notes and captures. |

## Tools

The release was built on Windows with Visual Studio 2026, MSVC 19.51, Windows SDK 10.0.26100, the June 2010 DirectX SDK, CMake 4.4, Git and Python 3.12. Install the Desktop development with C++ workload, x86 build tools and the .NET Framework 4 C# compiler. Packaging uses `pefile==2024.8.26`. Choose a short writable build path outside your checkout and Windows profile. Diagnostic strings can contain compiler paths.

## Compile the modules

From the root of the 1.1.0 source tree, run these commands in PowerShell.

```powershell
$Out = 'C:\NexoBuild'
python .\tools\build.py $Out
```

Use an empty destination. The initial Git fetch requires Internet access. For a source-only review, append `--prepare-only`. After reviewing the expanded `engine` directory, rerun with `--resume`. To select another installed CMake generator, pass `--generator`. Other toolchains are untested.

Both modules use Win32 Release, `BO1_LOCAL_MODULES`, `KISAK_DIRECT_CONNECT`, `KISAK_EXPERIMENTAL_SPLITSCREEN` and the offline menu overrides. `KISAK_SP` distinguishes Story from Multiplayer. Look in `$Out\bin` for `BO1Host.exe`, `BO1-Story.dll` and `BO1-Multiplayer.dll`. Keep symbols private for crash diagnosis. The build may emit upstream compiler warnings.

## Package the installer

Use [the exact x86 dependency list and hashes](../installer/dependencies.sha256). Supply the matching files in a separate directory from authorized SDK or redistributable packages. Preserve these subdirectories.

| Directory | Inputs |
| --- | --- |
| `DirectX` | Six June 2010 DirectX runtime setup files including the x86 D3DX9_43 cabinet. |
| `UCRT` | Windows SDK 10.0.19041.0 x86 Universal CRT redistributables. |
| `runtime` | MSVC 14.51.36247.0 x86 `msvcp140.dll` and `vcruntime140.dll`. |
| `SDL` | SDL 3.4.22 Win32 `SDL3.dll`. |

The pinned upstream tree provides the x86 Steam API library. The packager checks its hash. The player supplies the matching Bink library and installed game data. Do not add a game directory to the repository.

```powershell
python -m pip install pefile==2024.8.26
python .\tools\package.py $Out 'C:\NexoDependencies'
Get-ChildItem -LiteralPath "$Out\package\Entrega"
```

The packager stages 24 game payload files, verifies dependency hashes, validates controller image headers, checks PE imports and builds the installer and test harness. It writes the executable and `SHA256SUMS.txt` to the delivery directory. Package into a clean output tree. Build timestamps, compiler versions and paths can change the resulting digest. Compare the published checksum only with the published file.

## Runtime and storage

Steam libraries use a separate `NexoBO1.exe`. Elsewhere the launcher preserves the selected filename. It resolves private modules from `NexoBO1` and uses the original game directory for maps and video. Story handles Campaign and Zombies. A Multiplayer request starts the peer on demand. Both processes may exist during a handoff. The inactive mode waits while the active mode renders.

- [Mode coordination](../engine/overlay/src/win32/bo1_local.inl) handles handoff, readiness and shutdown. [Shared preferences](../engine/overlay/src/win32/bo1_prefs.inl) whitelist settings and actions. [Configuration storage](../engine/overlay/src/win32/bo1_store.inl) validates completed writes.
- [Lobby logic](../engine/overlay/src/ui/bo1_room.inl) assigns input ports, tracks each local pause menu and checks player availability. [Device handling](../engine/overlay/src/win32/bo1_devices.inl) uses SDL with an XInput fallback. [Profile storage](../engine/overlay/src/ui/bo1_profile_store.h) alternates between two generations per mode.
- [Archive indexing](../engine/overlay/src/universal/bo1_index.inl) caches directory metadata. [Renderer changes](../engine/changes/gfx_d3d.patch) cover presentation, texture streaming and draw-time checks. GPU residency and timing vary by hardware.
- [Checkpoint recovery](../engine/changes/game_mp.patch) clears old marks before model reconstruction. [Transform validation](../engine/overlay/src/gfx_d3d/mark_bones.h) checks the bone and finite transform before the renderer consumes a mark.
- [Guest controls](../engine/overlay/src/client/bo1_guest_keys.h), [pause state](../engine/overlay/src/ui/bo1_pause.inl), [feedback](../engine/overlay/src/ui/bo1_feedback.h) and [Zombies end state](../engine/overlay/src/client/bo1_zm_end.h) separate per-player events from shared transitions.
- [Frame clock](../engine/overlay/src/qcommon/bo1_frame_clock.h), [CPU topology](../engine/overlay/src/qcommon/bo1_processors.h), [save scheduling](../engine/overlay/src/qcommon/bo1_save_schedule.h), [D3D9 queries](../engine/overlay/src/gfx_d3d/bo1_d3d9_queries.h) and [adaptive buffers](../engine/overlay/src/gfx_d3d/bo1_flow.h) are covered in the [measurement notes](validation-1.0.4.md).
- [Installer transaction](../installer/Motor.cs) checks the selected path, performs verified writes, stores recovery data and replaces the launcher last. [Discovery](../installer/Disco.cs) handles Steam libraries, known locations and manual selection.

## Installer localization

The installer, launcher and both engine modules must be updated together. The launcher checks the release and mode exported by each engine before passing control to it. See [local validation](validation-1.1.0.md) for the current checks.

- [Languages and messages](../installer/Localization.cs) map the current Windows user's UI language to a bundled catalog. The language selector keeps the override in memory. Workers report message keys and arguments so changing language can redraw the active status without running the operation again.
- [Main window](../installer/Ventana.cs) and [dialogs](../installer/Dialogs.cs) share the same language. The file picker, prompts and actions all use bundled strings. Windows and DirectX own any external permission and setup dialogs.
- [Catalogs](../installer/locales) are UTF-8 text with one `key=value` per line. Preserve the numeric placeholders, file names and product names. You can reorder placeholders to fit the target language. Avoid leading spaces, empty values and literal braces.

Run this check from the repository root with Python 3 before packaging.

```powershell
python installer/check_locales.py
```

The [validator](../installer/check_locales.py) checks all 14 catalogs against English, checks the picker order and rejects duplicate keys, missing values and parameter mismatches. Packaging runs the same check and embeds the text resources in both builds. No translation folder is copied into the game.

## Testing

In a Visual Studio Developer PowerShell session, run the standalone programs from the repository root. Leave assertions enabled. Repeat with the other target architecture to check x86 and x64.

```powershell
$Tests = Join-Path $env:TEMP ("nexo-tests-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $Tests | Out-Null
foreach ($Source in Get-ChildItem -Path 'tools/tests/*.cpp') {
    $Test = Join-Path $Tests $Source.BaseName
    cl.exe /nologo /EHsc /std:c++17 /UNDEBUG $Source.FullName "/Fo$Test.obj" "/Fe$Test.exe"
    if ($LASTEXITCODE) { throw "Build failed for $Test" }
    $TestArgs = @()
    if ($Source.BaseName -eq 'prompt_aa') { $TestArgs += 'assets/BO1-Prompts.bgra' }
    & "$Test.exe" @TestArgs
    if ($LASTEXITCODE) { throw "Test failed for $Test" }
}
```

The [prompt test](../tools/tests/prompt_aa.cpp) covers 160 tiles and 852 texture levels. The [XP test](../tools/tests/xp_footer.cpp) covers 128 placements in the pause menu and After Action Report. The [split-screen test](../tools/tests/split_policies.cpp) checks save scheduling, timer wraparound, distance weighting and texture budgets.

The [bot test](../tools/tests/split_bots.cpp) checks team and solo capacities over 39,600 inputs. To verify a recorded split-screen QA match, keep the matching `bots-<pid>.csv` and `roster-<pid>.csv` together and run `python tools/tests/check_split_bots.py path/to/bots-1234.csv coop 2`. The checker compares the final two seconds of server membership with the local client roster. Available cases are `coop`, `manual`, `dom`, `ffa`, `full` and `off`.

Both the Story and Multiplayer DLLs embed eight 256 × 256 player badges. The Zombies and Multiplayer lobbies use numbers 1–4 for local seats. The assets ship with the source. To regenerate them and export the vector masters, run `node tools/art/player_badges.cjs path/to/output` with `sharp` installed. Rebuild both DLLs after changing the artwork.

### Title, scoreboards and texture loading

Build [the texture tests](../tools/tests/initial_mips.cpp) with a C++17 compiler. They cover DXT block sizes, full-detail requests, incompatible headers and the effect selection rules. In Multiplayer a low-detail request can read the small mips first when the IWI sizes match an independently calculated 2D DXT chain. Promotions still use the normal full read. The IWD cache keeps the original 96 MiB threshold for regular writes and allows up to 12 MiB more for effects per module. Only complete archive entries with matching checksums are cached.

Run the following checks in a disposable local installation with the background QA switch enabled.

- Combine `BO1_QA_INTRO`, `BO1_QA_VIRTUAL` and `NEXO_QA_FAST_INTRO` to capture the keyboard, Xbox and PlayStation title prompts.
- During the split-screen tests, `NEXO_QA_GUEST_KEYS` checks the scoreboard of each guest. Use separate runs for `NEXO_QA_ZM_END` in Kino and `NEXO_QA_MP_END` in the Domination or co-op bot test.
- Use `NEXO_QA_TIMING` in a separate run to disable synchronous PNG readback. Compare the same map, mode, player count and display settings. The FX counters report managed texture preloads requested from D3D9. The skipped byte counter measures uncompressed payloads. Physical disk traffic depends on archive compression and the OS cache.

### Guest radar and HUD artwork

For an isolated four-seat Multiplayer run, set `BO1_N4_QA=1`, `BO1_QA_VIRTUAL=1`, `BO1_MENU_TRACE=splitpads`, `BO1_QA_PAD_MATCH=mp`, `NEXO_QA_BOTS=dom`, `NEXO_QA_GUEST_KEYS=1` and `NEXO_QA_RADAR=1` in the test process environment. The offline fixture supplies radar states to guest slots on the local server. Save the matching Multiplayer trace and run `python tools/tests/check_guest_radar.py path/to/trace.log`. It checks each guest's state sequence, relative sweep rates, reset, text count and scoreboard actions. Use the game captures to inspect placement.

The [HUD generator](../tools/art/hud.cjs) writes four SVG designs and transparent 256 × 256 PNGs to [bo1_hud](../engine/overlay/src/win32/bo1_hud). Run `node tools/art/hud.cjs` with Sharp installed to regenerate them. Both modules embed the PNGs. Rebuild both after any artwork change. The [sampling code](../engine/overlay/src/gfx_d3d/bo1_sampling.inl) also filters selected native textures and font pages at runtime. See [limits and coverage](validation-1.1.0.md).

### Player badges

The lobby numbers players in join order. Each badge shares its row's vertical center with the name. A 15-unit square in a 16-unit row leaves a gap between seats. After viewport scaling, the renderer snaps the square to whole pixels and keeps the same width and height.

The [Multiplayer lobby](../engine/overlay/src/ui/bo1_split_lobby.inl) and [Zombies lobby](../engine/overlay/src/ui/bo1_zombie_lobby.inl) share [row and text measurements](../engine/overlay/src/ui/bo1_lobby_metrics.h) on a 480-line grid. Menu actions use 17-unit hit areas with a 19-unit step within each group. Names and join prompts share a left inset of 34.5 units. Multiplayer uses a separate baseline for plain text and keeps the original black strips at 39% and 24% opacity. Zombies allows room for inline controller icons.

At 1675 × 941, Multiplayer rows begin at y = 110 and span 31 or 32 pixels. Check the selected action and its prompt on both the main and options pages. Verify that the names and the controller connection hint share a left edge and that the player count lines up with the right edge of the roster.

The renderer integrates the embedded image in premultiplied alpha at the target size. A CPU filter inspired by [SMAA](https://www.iryoku.com/smaa/) detects luminance and alpha edges, follows steps along the edge and blends in the dominant direction. The filter runs when the renderer creates the texture for that seat and size. The original mip chain remains available if the device cannot create the exact texture or the target exceeds the embedded resolution.

Build `tools/tests/player_badges.cpp` as C++17 with assertions enabled. Run it to check row alignment, separation, diagonal edges, transparency and padded texture rows. In both Zombies and Multiplayer QA runs, compare the reported `target` and `texture` sizes for each seat. A single mip level indicates the exact-size path. The PNG previews illustrate the source artwork. Use the in-game captures to inspect runtime filtering.

Run installation and restoration tests in an isolated, disposable game fixture. The developer harness `Ensayar.exe` expects a sibling `Control Final` test directory with a marker, matching binaries and a legacy diagram fixture. It writes and corrupts test files deliberately. **Never point it at a live game or a save folder.** It is excluded from the public installer. See the [release test matrix](release-1.1.0.md#verification) for expected behavior.

The harness also checks locale matching, interface changes during a simulated busy state, nested errors and manual file selection. It captures the main window, file picker and both confirmations in all 14 languages. Treat the resulting screenshots as private until you check the paths and drive names.

When reporting a failure include the exact release tag, mode, map, controller connection and steps. Keep crash dumps, absolute paths and private profiles out of public issues.
