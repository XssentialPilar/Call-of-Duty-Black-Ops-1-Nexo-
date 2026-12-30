[Nexo BO1](../README.md) / Developer guide

# Build NEXO BO1 1.4.1

To play without compiling, use the [Windows installer](install.md). Build from the 1.4.1 source tree to match the protocol on other PCs. Keep local test packages, symbols and user data separate from release assets.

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

The release was built on Windows with Visual Studio 2026, MSVC 19.51, Windows SDK 10.0.26100, the June 2010 DirectX SDK, CMake 4.4, Git and Python 3.12. Install the Desktop development with C++ workload, x86 and x64 build tools, the .NET Framework 4 C# compiler and the v4.0 Client Profile reference assemblies. Packaging uses `pefile==2024.8.26`. Choose a short writable build path outside your checkout and Windows profile. Diagnostic strings can contain compiler paths.

## Compile the modules

From the root of the 1.4.1 source tree, run these commands in PowerShell.

```powershell
$Out = 'C:\NexoBuild'
python -m pip install pefile==2024.8.26
python .\tools\build.py $Out --native-audio-only
```

Use an empty destination. The initial Git fetch requires Internet access. For a source-only review, append `--prepare-only`. After reviewing the expanded `engine` directory, rerun with `--resume`. Keep `--native-audio-only` when resuming, packaging and checking the release. To select another installed CMake generator, pass `--generator`. Other toolchains are untested.

The Windows build prepares Mbed TLS 4.1.2 LTS with TF-PSA-Crypto 1.1.2 in the sibling directory `$Out\dtls\install` before compilation. See [the SDK preparation script](../tools/prepare_dtls.py) for the release archive digest and Win32 build options. Keep the SDK together with the binaries when packaging so that the build can include verified license notices. [LAN protocol and test procedure, in Spanish](seguridad-lan.md).

The [network release header](../engine/overlay/src/client/bo1_network_version.h) sets `0x01040100` and `nexo-bo1-1.4.1://`. Both modes require an exact release match for LAN discovery, joining by IP and game access. Create new Online invitations after updating. The per-peer transport negotiates DTLS 1.2 with `TLS_PSK_WITH_AES_256_GCM_SHA384`. Version matching separates incompatible protocols. It cannot attest to the remote binary or identify a player.

The build also runs [prepare_ice.py](../tools/prepare_ice.py) for the pinned Win32 [libjuice 1.7.6](https://github.com/paullouisageneau/libjuice/tree/9924b454794e00237192c799b7d07d9c7b00af2e) dependency. The installer includes the [MPL 2.0 license](libjuice-MPL-2.0.txt) in its notices. Keep the SDK folders together when running the transport fixture.

From the repository root, run these checks after the build. The first command runs both native modules' transport tests on this machine. Use a C++17 compiler with assertions enabled for the standalone clock and profile tests. The profile test creates a temporary directory, checks Windows data protection and exercises recovery, concurrent saves and legacy data. Supply a new directory for every run.

```powershell
python .\tools\qa\validate_secure_lan.py "$Out\dtls\install" --json "$Out\channels.json"
g++ -std=c++17 -O2 .\tools\tests\lan.cpp -o "$Out\lan-clock.exe"
& "$Out\lan-clock.exe"
g++ -std=c++17 -O2 -static .\tools\tests\protected_profiles.cpp -o "$Out\profiles.exe" -lcrypt32
& "$Out\profiles.exe" (Join-Path $Out ([guid]::NewGuid().ToString("N")))
```

Both modules use Win32 Release, `BO1_LOCAL_MODULES`, `KISAK_DIRECT_CONNECT`, `KISAK_EXPERIMENTAL_SPLITSCREEN` and the offline menu overrides. `KISAK_SP` distinguishes Story from Multiplayer. Look in `$Out\bin` for `BO1Host.exe`, `BO1-Story.dll` and `BO1-Multiplayer.dll`. Keep symbols private for crash diagnosis. The build may emit upstream compiler warnings.

### Direct connection checks

Run the router and restricted network tests with a Win32 MSVC toolchain. Both use loopback sockets. The first checks PCP, NAT-PMP and UPnP lease negotiation, relative control URLs, denial, renewal and cleanup. The second starts two local game transport processes. Its one-link cases pass only a host invitation, discard all LAN shortcuts and require the advertised endpoint to match the simulated router port or local STUN response. They exercise lease loss, the first dropped UDP datagram, password authentication, roster verification and delayed packets. A separate reverse-mode regression drops incoming UDP until both peers have sent a packet. The optional `--blocked` test adds a full 30-second attempt and 90-second retry against a silent socket.

```powershell
python .\tools\qa\validate_room_port.py
python .\tools\qa\validate_filtered_ice.py "$Out\dtls\install" --blocked
```

Add `--late-paste` to the second command to hold the Zombies invitation for 34 seconds, past the first ICE check. The reverse test measures time from guest link creation to roster verification, including the simulated delivery delay.

Only the test binary substitutes loopback gateway addresses. Neither the simulated gateways nor the test executable ships with the installer. The simulation assumes stable port mappings. Matching results on separate networks require an independent test with two PCs.

To exercise the regular transport with a delayed host, add `--delayed` to `validate_secure_lan.py`. The separate `--stun` flag enables live Cloudflare STUN queries. These tests use the same game transport in separate processes on one PC and do not ask the real router for a mapping.

### Per-player transport checks

Run the [local TURN fixture](../tools/qa/validate_turn.py) after preparing both SDKs. Leave assertions enabled. The first command compiles the real transport and creates a disposable, filtered copy of libjuice. Use a new work directory after changing either dependency. Rebuild without `--reuse` after changing the transport or its tests.

```powershell
$Sdk = Join-Path $Out 'dtls\install'
$Work = Join-Path $Out 'turn-test'
python -B tools/qa/validate_turn.py $Sdk --work $Work
foreach ($Case in 'full','stream-direct','stream','restart','refresh') {
    python -B tools/qa/validate_turn.py $Sdk --work $Work --reuse --case $Case
    if ($LASTEXITCODE) { throw "Failed TURN test $Case" }
}
```

The suite runs in Multiplayer and Story (Zombies). A local UDP server issues real TURN allocations with per-run credentials. A loopback WebSocket simulates the backup. The test version substitutes a loopback address for STUN and never reads the Windows credential. The first run covers direct recovery, TURN on one or both PCs, rejected credentials, concurrent routes on a single invitation, latency changes, one-way loss and a relay shutdown. The transfer tests verify game records after DTLS authentication. Check `--case full` for 17 or 3 guests plus the host.

Use `--reuse --case full --repeat 32` with the same work folder to stress simultaneous disconnects. Every participant must finish the authenticated exchange and exit successfully. On Windows, dedicated UDP sockets use the libjuice THREAD reader. It interrupts the wait and joins the reader before closing its socket. The host retains the shared MUX listener. The standalone fixture drains its background cleanup jobs before shutting down Winsock.

The two stream tests generate 540 independent 1,264-byte payloads at 30, 60 and 120 updates per second. They interrupt one direction twice for 700 ms. The sender never retries application frames. The test rejects duplicates and measures arrival gaps separately from its final 48 request/reply checks. The refresh test lasts about eleven minutes per mode. It leaves the guest idle for 125 seconds and requires the original association to remain usable past the invitation and first TURN allocation lifetimes. These are loopback checks. See [the two-PC test guide](guia-1.4.1.md#online-p2p-de-nexo) for separate networks.

Use `--case restart` to discard the host's allocations, restart the local relay on the same endpoint and verify a return from the backup on the original session. Run `python -I -B tools/qa/validate_turnix_free.py` to exercise the optional host credential issuer with synthetic API replies and a simulated Windows vault. It requires no external connection or account.

Only a local Windows generic credential named `NEXO-BO1-TURN` enables a TURN allocation on that PC. An invitation cannot supply the server or a provider password. The public installer contains no credentials, test server, test switches for routing, subscription or billing setup.

### Automatic bridge checks

From the repository root, use the same Win32 compiler and SDK as the direct tests. Each command builds both modes unless you add `--mode MP` or `--mode SP`. These tests run locally by default.

```powershell
python -B tools/qa/validate_bridge.py "$Out\dtls\install"
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --direct
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --mixed
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --upgrade
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --interrupt
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --full
python -B tools/qa/validate_bridge.py "$Out\dtls\install" --soak
```

The [loopback fixture](../tools/qa/validate_bridge.py) sends direct attempts to a silent UDP socket. It requires a verified roster and 48 private echoes through a simulated WebSocket channel. It checks message sizes and rates, corrupts and repeats packets, and verifies that opening the channel alone cannot admit a guest.

Use `--direct` to check direct priority, service outages, rate limits, redirects, older links and opting out. Use `--mixed` to put a direct guest and a relayed guest in one room. The remaining runs cover upgrading to UDP, losing that mapping, reconnecting both ends after invitation rotation, and full 18- and 4-player rooms.

Use `--soak` for 265 encrypted echoes in each mode. The one-minute invitation must expire while the admitted guest continues through 130 seconds. The test keeps traffic flowing, so this also checks that the inactivity threshold is separate from total session duration.

The [bridge client](../engine/overlay/src/client/bo1_bridge_winhttp.inl) and the directory use one [WinHTTP policy](../engine/overlay/src/client/bo1_http_policy.inl) for TLS 1.2 or 1.3, certificate checks including revocation, and rejection of redirects and automatic credentials. The [room protocol](../engine/overlay/src/client/bo1_bridge.inl) encrypts the transport envelopes before the WebSocket worker sees them. Every route uses the established DTLS association or requires the password exchange and DTLS verification. A service connection or channel event alone grants no seat.

For a small Internet check, run the first command with `--live`. This opens two real TLS connections to [itty.ws](https://ittysockets.com/terms) per mode with synthetic users and no saved player data. The service can see connection metadata. Keep capacity and failure injection tests on loopback. The local service address, synthetic STUN responder and UDP filter require the standalone test build. The shipping modules keep the WebSocket endpoint fixed. The installer can store a separate, optional TURN credential in Windows.

## LAN diagnostics on Windows

The LAN build links a separate MAP and PDB for each of the three Release images. The host and selected source files for startup, LAN transport and menus have line records through MSVC /Z7. Other engine units retain the normal Release settings. Use the same build of the image and its symbol files to diagnose an issue. Keep a private copy of these files before rebuilding.

Install pefile as listed above. Pass `--verify-symbols` to the build or check an existing output without compiling it again.

```powershell
python .\tools\symbols.py "$Out\bin" --output "$Out\symbols.json"
```

The check compares each Win32 image with its CodeView record and PDB identifier and revision. It checks the MAP name, timestamp, base and entry point against the image. The report records hashes of all nine files. Keep MAP and PDB files out of the playable package.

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
python .\tools\package.py $Out 'C:\NexoDependencies' --native-audio-only
python .\tools\qa\validate_images.py "$Out\package\Payload" --native-audio-only
Get-ChildItem -LiteralPath "$Out\package\Entrega"
```

The [installer builder](../installer/Compilar.py) requires 45 core files plus the generated StringEd catalogs for the native audio release. It counts DirectX and UCRT dependencies separately. Packaging checks dependency hashes, controller image headers and PE imports, then builds the installer and test harness. It writes `Nexo-BO1-1.4.1-AudioNativo.exe` and `SHA256SUMS.txt` to the delivery directory. Package into a clean output tree. Build timestamps, compiler versions and paths can change the resulting digest. Compare the published checksum only with the published file.

## Language provider and catalogs

The build processes [the UTF-8 catalogs](../engine/text) with [compile_text.py](../tools/compile_text.py), writes the StringEd files below `bin/Languages` and builds the [private Win32 provider](../engine/languages). Rebuild the provider and launcher after changing any catalog so the embedded digests match. Include all optional packs in the installer. The player chooses which to install.

Run [the text compiler checks](../tools/qa/validate_text_guard.py) and the [provider tests](validation-player-language.md) before packaging. Keep any inventory of original game assets outside the source tree.

## Audio and compatibility

The 1.4.1 release uses [native Windows audio](windows-audio.md). The build skips the external renderer and its dependencies. The native launcher ignores any external renderer files left by a previous installation. Packaging and [image validation](../tools/qa/validate_images.py) check that the payload matches the native launcher.

The installer targets .NET Framework 4 Client Profile on x86. Microsoft lists [XP SP3 and Vista SP1 for .NET 4](https://www.microsoft.com/en-us/download/details.aspx?id=24872). On these legacy systems the installer offers selection and diagnosis. The engine requires Windows 7 SP1 or later and [updated DLL loader functions](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-adddlldirectory). The test harness simulates platform checks and missing functions, with live tests on Windows 11. Validate each additional target in a separate environment before claiming support.

## Runtime and storage

The installer uses a separate `NexoBO1.exe` for Steam libraries and preserves the selected filename elsewhere. It resolves private modules from `NexoBO1` and uses the original game directory for maps and video. Story handles Campaign and Zombies. A Multiplayer request starts the peer on demand. Both processes may exist during a handoff. The inactive mode waits while the active mode renders.

- [Mode coordination](../engine/overlay/src/win32/bo1_local.inl) handles handoff, readiness and shutdown. [Shared preferences](../engine/overlay/src/win32/bo1_prefs.inl) whitelist settings and actions. [Configuration storage](../engine/overlay/src/win32/bo1_store.inl) validates completed writes.
- [Lobby logic](../engine/overlay/src/ui/bo1_room.inl) assigns input ports, tracks each local pause menu and checks player availability. [Device handling](../engine/overlay/src/win32/bo1_devices.inl) uses SDL with an XInput fallback. [Profile storage](../engine/overlay/src/ui/bo1_profile_store.h) alternates between two generations per mode.
- [Campaign storage](../engine/overlay/src/game_mp/bo1_checkpoint_disk.h) stages a DPAPI-protected image per Windows user, then promotes the committed checkpoint to `players\campaign.nxs` and retains `campaign.nxs.bak`. Resume checks mission progress and the map and script identities. A pending write alone cannot replace a committed save.
- [Match tracking](../engine/overlay/src/ui/bo1_match_progress.h) reads each local seat's own row from the snapshot ring, including assists. Full map changes reset the baseline. Fast round restarts keep it. [Player settings](../engine/overlay/src/ui/bo1_player_page.inl) display these records separately from Campaign. The archived MP setting `nexo_record_matches` controls [local Player 1 recordings](../engine/overlay/src/client_mp/bo1_local_replay.inl) independently of statistics.
- [Archive indexing](../engine/overlay/src/universal/bo1_index.inl) caches directory metadata. [Renderer changes](../engine/changes/gfx_d3d.patch) cover presentation, texture streaming and draw-time checks. GPU residency and timing vary by hardware.
- [Checkpoint recovery](../engine/changes/game_mp.patch) clears old marks before model reconstruction. [Transform validation](../engine/overlay/src/gfx_d3d/mark_bones.h) checks the bone and finite transform before the renderer consumes a mark.
- [Guest controls](../engine/overlay/src/client/bo1_guest_keys.h), [pause state](../engine/overlay/src/ui/bo1_pause.inl), [feedback](../engine/overlay/src/ui/bo1_feedback.h) and [Zombies end state](../engine/overlay/src/client/bo1_zm_end.h) separate per-player events from shared transitions.
- [Frame clock](../engine/overlay/src/qcommon/bo1_frame_clock.h), [CPU topology](../engine/overlay/src/qcommon/bo1_processors.h), [save scheduling](../engine/overlay/src/qcommon/bo1_save_schedule.h), [D3D9 queries](../engine/overlay/src/gfx_d3d/bo1_d3d9_queries.h) and [adaptive buffers](../engine/overlay/src/gfx_d3d/bo1_flow.h) are covered in the [measurement notes](validation-1.0.4.md).
- [Installer transaction](../installer/Motor.cs) checks the selected path, performs verified writes, stores recovery data and replaces the launcher last. [Discovery](../installer/Disco.cs) handles Steam libraries, known locations and manual selection.

## Installer localization

Update the installer, launcher and both engine modules together. The launcher checks BO1_RuntimeVersion before handing off to either engine. The module ABI identifiers are independent of the package revision. The native launcher embeds [SHA-256 digests for six core files and the language provider](../tools/private_images.py). Link it last. The packager derives the installer filename from the manifest and the audio build flag. It checks the file and product versions of the launcher, installer and test harness. See [earlier LAN validation](validation-1.3.1.md) and [earlier local checks](validation-1.1.0.md).

- [Languages and messages](../installer/Localization.cs) map the current Windows user's UI language to a bundled catalog. The language selector keeps the override in memory. Workers report message keys and arguments so changing language can redraw the active status without running the operation again.
- [Main window](../installer/Ventana.cs) and [dialogs](../installer/Dialogs.cs) share the same language. The title and executable filter in the native file picker follow the installer language. Windows supplies the navigation and buttons. Click the executable selection button or press Ctrl+O. The shell selects the modern dialog or its classic counterpart. Full disk discovery runs only when requested.
- [Catalogs](../installer/locales) are UTF-8 text with one `key=value` per line. Preserve the numeric placeholders, file names and product names. You can reorder placeholders to fit the target language. Avoid leading spaces, empty values and literal braces.

Run this check from the repository root with Python 3 before packaging.

```powershell
python installer/check_locales.py
```

The [validator](../installer/check_locales.py) checks all 14 catalogs against English, checks the picker order and rejects duplicate keys, missing values and parameter mismatches. Packaging runs the same check and embeds the text resources in both builds. No translation folder is copied into the game.

## Testing

In a Visual Studio Developer PowerShell session, run the standalone programs from the repository root. Leave assertions enabled. Repeat with the other target architecture to check x86 and x64. The separate Win32 campaign test needs the expanded engine tree. Set `$Out` as above before running these commands.

```powershell
$Tests = Join-Path $env:TEMP ("nexo-tests-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $Tests | Out-Null
foreach ($Source in Get-ChildItem -Path 'tools/tests/*.cpp') {
    if ($Source.BaseName -in 'dtls','campaign_disk','campaign_info','menu_cues') { continue }
    $Test = Join-Path $Tests $Source.BaseName
    cl.exe /nologo /EHsc /std:c++20 /UNDEBUG /Iengine/overlay/src /Iengine/overlay/src/sound $Source.FullName "/Fo$Test.obj" "/Fe$Test.exe" /link ole32.lib uuid.lib
    if ($LASTEXITCODE) { throw "Build failed for $Test" }
    $TestArgs = @()
    if ($Source.BaseName -eq 'prompt_aa') { $TestArgs += @('assets/BO1-Prompts.bgra','assets/BO1-Controls.bgra') }
    if ($Source.BaseName -eq 'protected_profiles') { $TestArgs += (Join-Path $Tests 'profiles') }
    $Work = Join-Path $Tests ($Source.BaseName + '-data')
    New-Item -ItemType Directory -Path $Work | Out-Null
    if ($Source.BaseName -eq 'prompt_aa') {
        $TestArgs = $TestArgs | ForEach-Object { (Resolve-Path -LiteralPath $_).Path }
    }
    Push-Location -LiteralPath $Work
    try {
        & "$Test.exe" @TestArgs
        if ($LASTEXITCODE) { throw "Test failed for $Test" }
    } finally { Pop-Location }
}
foreach ($Mode in 'KISAK_MP','KISAK_SP') {
    foreach ($Name in 'campaign_info','menu_cues') {
        $Test = Join-Path $Tests "$Name-$Mode"
        cl.exe /nologo /EHsc /std:c++20 /UNDEBUG "/D$Mode" "/I$Out\engine\src" "tools/tests/$Name.cpp" "/Fo$Test.obj" "/Fe$Test.exe"
        if ($LASTEXITCODE) { throw "Build failed for $Test" }
        & "$Test.exe"
        if ($LASTEXITCODE) { throw "Test failed for $Test" }
    }
}
python -B tools/qa/validate_campaign_disk.py "$Out\engine\src"
if ($LASTEXITCODE) { throw "Campaign storage test failed" }
```

The [campaign disk test](../tools/qa/validate_campaign_disk.py) writes synthetic data and reopens it in a second process. It checks the previous generation, incomplete writes, stale progress and a new campaign. The [record test](../tools/tests/match_progress.cpp) exercises seat ownership, map changes, killcams, final scores and replay exclusion. The [LAN test](../tools/tests/lan_version.cpp) checks discovery, lobby traffic and Playercards across releases. These isolated tests do not establish campaign restore or demo playback in every map.

For a disposable MP settings run, set `BO1_N4_QA=1`, `BO1_MENU_TRACE=settings`, `BO1_QA_SETTINGS=mp` and `NEXO_QA_PLAYER=1` in the test process only. Look for `Player replays PASS` and the `player_replays` capture. This checks the selector and restores its initial value. Test recording and playback separately. For an isolated MP launch, use BO1_N4_QA=1, BO1_MENU_TRACE=lan, NEXO_QA_LAN=mp, NEXO_QA_POV set to a locally recorded name without its extension and NEXO_QA_POV_END=1. Use a recording with at least 20 seconds of gameplay. Require both PASS local POV replay and PASS local POV end for the same PID, then check the exit code. See [1.3.12 test results in Spanish](validation-1.3.12.md).

The transport unit test requires the x86 SDK. In an x86 Developer PowerShell, reuse the output folder from the build.

```powershell
$SDK = Join-Path $Out 'dtls\install'
cl.exe /nologo /MD /EHsc /O2 /std:c++17 /UNDEBUG "/I$SDK\include" tools/tests/dtls.cpp engine/overlay/src/client/bo1_dtls.cpp "/Fo$Out\\" "/Fe$Out\dtls-test.exe" /link "/LIBPATH:$SDK\lib" mbedtls.lib mbedx509.lib tfpsacrypto.lib bcrypt.lib advapi32.lib
if ($LASTEXITCODE) { throw "DTLS test build failed" }
& "$Out\dtls-test.exe"
python -B tools/qa/validate_keyboard.py "$Out\engine"
```

To check individual camera projection, pass a split-screen trace from the relevant build to [check_ads.py](../tools/tests/check_ads.py) with the correct local seat count. The script compares camera FOV with the weapon values recorded in the trace. The [shadow](../tools/qa/verificar_sombras.py) and [visibility](../tools/qa/verificar_culling.py) scripts cover separate rendering decisions. Keep traces private.

The [prompt test](../tools/tests/prompt_aa.cpp) covers 448 tiles and 2,580 texture levels. The [XP test](../tools/tests/xp_footer.cpp) checks translated labels, progress markers, rank icons and button placement in the pause menu, After Action Report, Playercard and Combat Record. The [split-screen test](../tools/tests/split_policies.cpp) checks save scheduling, timer wraparound, distance weighting and texture budgets.

The [bot test](../tools/tests/split_bots.cpp) checks 39,600 split-screen combinations and 437,600 network combinations. It covers team limits, Free-for-All and human reservations when a guest appears both in the lobby and on a network route. To verify a recorded split-screen QA match, keep the matching `bots-<pid>.csv` and `roster-<pid>.csv` together and run `python tools/tests/check_split_bots.py path/to/bots-1234.csv coop 2`. The checker compares the final two seconds of server membership with the local client roster. Available cases are `coop`, `manual`, `dom`, `ffa`, `full` and `off`.

Both the Story and Multiplayer DLLs embed eight 256 × 256 player badges. The Zombies and Multiplayer lobbies use numbers 1–4 for local seats. The assets ship with the source. To regenerate them and export the vector masters, run `node tools/art/player_badges.cjs path/to/output` with `sharp` installed. Rebuild both DLLs after changing the artwork.

### Title, scoreboards and texture loading

Build [the texture tests](../tools/tests/initial_mips.cpp) with a C++17 compiler. They cover DXT block sizes, full-detail requests, incompatible headers and the effect selection rules. In Multiplayer a low-detail request can read the small mips first when the IWI sizes match an independently calculated 2D DXT chain. Promotions still use the normal full read. The IWD cache keeps the original 96 MiB threshold for regular writes and allows up to 12 MiB more for effects per module. Only complete archive entries with matching checksums are cached.

Run the following checks in a disposable local installation with the background QA switch enabled.

- Combine `BO1_QA_INTRO`, `BO1_QA_VIRTUAL` and `NEXO_QA_FAST_INTRO` to capture the keyboard, Xbox and PlayStation title prompts.
- During the split-screen tests, `NEXO_QA_GUEST_KEYS` checks the scoreboard of each guest. Use separate runs for `NEXO_QA_ZM_END` in Kino and `NEXO_QA_MP_END` in the Domination or co-op bot test.
- Use `NEXO_QA_TIMING` in a separate run to disable synchronous PNG readback. Compare the same map, mode, player count and display settings. The FX counters report managed texture preloads requested from D3D9. The skipped byte counter measures uncompressed payloads. Physical disk traffic depends on archive compression and the OS cache.

### Guest radar and HUD artwork

For an isolated four-seat Multiplayer run, set `BO1_N4_QA=1`, `BO1_QA_VIRTUAL=1`, `BO1_MENU_TRACE=splitpads`, `BO1_QA_PAD_MATCH=mp`, `NEXO_QA_BOTS=dom`, `NEXO_QA_GUEST_KEYS=1` and `NEXO_QA_RADAR=1` in the test process environment. The offline fixture supplies radar states to guest slots on the local server. Save the matching Multiplayer trace and run `python tools/tests/check_guest_radar.py path/to/trace.log`. It checks each guest's state sequence, relative sweep rates, reset, text count and scoreboard actions. Use the game captures to inspect placement.

The [HUD generator](../tools/art/hud.cjs) writes three SVG designs and transparent 256 × 256 PNGs to [bo1_hud](../engine/overlay/src/win32/bo1_hud). Run `node tools/art/hud.cjs` with Sharp installed to regenerate them. A [separate generator](../engine/artwork/waypoints/build.py) reads the 14 translated revive labels. With `resvg_py` installed, run `python -B engine/artwork/waypoints/build.py --check` to check the committed artwork. Omit `--check` to regenerate it. Both modules embed the PNGs. Rebuild both after any artwork change. The [sampling code](../engine/overlay/src/gfx_d3d/bo1_sampling.inl) also filters selected native textures and font pages at runtime. See [limits and coverage](validation-1.1.0.md).

### Player badges

The lobby numbers players in join order. Each badge shares its row's vertical center with the name. A 15-unit square in a 16-unit row leaves a gap between seats. After viewport scaling, the renderer snaps the square to whole pixels and keeps the same width and height.

The [Multiplayer lobby](../engine/overlay/src/ui/bo1_split_lobby.inl) and [Zombies lobby](../engine/overlay/src/ui/bo1_zombie_lobby.inl) share [row and text measurements](../engine/overlay/src/ui/bo1_lobby_metrics.h) on a 480-line grid. Menu actions use 17-unit hit areas with a 19-unit step within each group. Names and join prompts share a left inset of 34.5 units. Multiplayer uses a separate baseline for plain text and keeps the original black strips at 39% and 24% opacity. Zombies allows room for inline controller icons.

At 1675 × 941, Multiplayer rows begin at y = 110 and span 31 or 32 pixels. Check the selected action and its prompt on both the main and options pages. Verify that the names and the controller connection hint share a left edge and that the player count lines up with the right edge of the roster.

The renderer integrates the embedded image in premultiplied alpha at the target size. A CPU filter inspired by [SMAA](https://www.iryoku.com/smaa/) detects luminance and alpha edges, follows steps along the edge and blends in the dominant direction. The filter runs when the renderer creates the texture for that seat and size. The original mip chain remains available if the device cannot create the exact texture or the target exceeds the embedded resolution.

Build `tools/tests/player_badges.cpp` as C++17 with assertions enabled. Run it to check row alignment, separation, diagonal edges, transparency and padded texture rows. In both Zombies and Multiplayer QA runs, compare the reported `target` and `texture` sizes for each seat. A single mip level indicates the exact-size path. The PNG previews illustrate the source artwork. Use the in-game captures to inspect runtime filtering.

Run installation and restoration tests in an isolated, disposable game fixture. The developer harness `Ensayar.exe` expects a sibling `Control Final` test directory with a marker, matching binaries and a legacy diagram fixture. It writes and corrupts test files deliberately. **Never point it at a live game or a save folder.** It is excluded from the public installer. See [installer and Campaign validation](validacion-1.4.1-perfil.md).

The harness also checks locale matching, interface changes during a simulated busy state, nested errors and manual file selection. It checks the settings of both system file dialogs without interacting with the shell. It captures the main window, TURN dialog and confirmations in all 14 languages. Treat the resulting screenshots as private until you check the paths and drive names.

When reporting a failure include the exact release tag, mode, map, controller connection and steps. Keep crash dumps, absolute paths and private profiles out of public issues.
