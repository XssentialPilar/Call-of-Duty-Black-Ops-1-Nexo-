[Nexo BO1](../README.md) / [Release 1.0.4](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.0.4.md) / Verification

# Nexo BO1 1.0.4 · Test coverage

## Release verification

The release review applied all 20 patches to the pinned upstream revision and checked 213 prepared files against the reference tree. Nine standalone test programs passed on both x86 and x64. All 34 installer checks passed on a disposable fixture. The installer contains 14 catalogs of 88 entries each. Repackaging the tested binaries produced an identical managed resource section, including 24 game payload entries, six DirectX files and 43 Universal CRT files. The two package files differ in build metadata. Use the [published installer hash](install.md#verify-the-download) to check the download.

The in-game observations below span several 1.0.4 development builds. The last Story module received the Zombies fix after the guest input sessions. Multiplayer and the launcher stayed unchanged in that step. The timing runs describe the tested scenes and hardware. They are not a forecast for another PC.

## Multiplayer stability

The recorded failure followed a slot change. A timed event reached the server with a zero item index. The local multiplayer build checks the index before dispatch. The check is confined to that event. It does not suppress assertions or disable the independent effect that follows.

## Split-screen checks

Use isolated test profiles. Run the checks in Zombies and Multiplayer. Repeat with two, three and four seats, alternating which player opens the first menu.

1. Open a single menu. Verify the native menu, focus highlight and background stay inside that viewport. Its HUD should disappear while gameplay continues elsewhere.
2. Verify guests cannot restart or exit the match. In Zombies, open Settings as a guest and return. Host focus should stay put.
3. Open every menu. Check both pause flags and compare server and client time after the next simulation tick. The badge must appear only after confirmation.
4. Close one menu. Both clocks must advance again. Close the remaining menus and check the compass, score, context prompts, round display and ammunition for each player. The introductory mode label and match status must never overlap.
5. Test a mode change and a coordinated exit. Verify the saved profile, then reopen it. Never use the installer test harness on a real installation.

## Frame pacing

The local runtime samples main-loop intervals in memory. It skips initial warm-up and full pauses. A single summary appears in the mode log after a session or normal exit. The interval counts are CPU-side measurements. Use display timing data to assess presentation.

| Field | Meaning |
| --- | --- |
| play intervals, over50, maxMs | Sample count, intervals longer than 50 ms and longest interval |
| autoConfig, statsChecks | Automatic configuration attempts and offline statistics checks |
| savesOver16, maxSaveMs | Scheduled checks taking over 16 ms and longest check. Manual saves, exit, checkpoints and separate split profiles are excluded. |

In background QA, set NEXO_QA_TIMING to suppress PNG readback. NEXO_QA_DISPLAY_LOST simulates a temporary display loss for the standby loader. Keep those flags out of normal launch settings. A simulated outage tests retry handling only.

The high-detail texture window uses 92%, 88% or 84% of the configured radius for two, three or four views. Distance weighting starts beyond the nearest quarter of that radius. This affects texture requests only. The budget allows a single oversized request to avoid starvation. Initial preload uses the original request count.

## Timing and Direct3D 9

The main loop now carries fractional QPC ticks across deadlines. It resynchronizes after a late frame or a change in refresh rate or VSync. The adaptive guard estimates wake-up latency and its variation. The final active wait is limited to the last 45 microseconds of a timer slice. Windows can still deschedule the thread. The legacy simulation continues to receive positive integer milliseconds. The CPU frequency in the diagnostic is a Windows reference value. QPC has its own independent frequency. See [Microsoft on QPC](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps), the [SDL precision delay discussion](https://github.com/libsdl-org/SDL/issues/10210) and [Windows timer experiments](https://www.siliceum.com/en/blog/post/windows-high-resolution-timers/).

Startup reads the system CPU sets and process defaults where supported, using the process affinity mask and topology APIs as a fallback. SMT siblings count once per physical core. On a verified hybrid topology only the main and render threads may receive preferred fast processors. On homogeneous cores placement stays with the OS. The old graphics preset score remains separate so that detection does not reset player settings. See [CPU set records](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-system_cpu_set_information) and [thread placement hints](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadidealprocessor).

Each of the two rotating scene buffers and the compositor owns a distinct event query. The last normal split view signals completion of the scene. Auxiliary views retain their own path. The backend drops the unused swap marker and the unissued flush query. Readiness checks first try a non-flushing read. A pending generation can request a submission at most once per millisecond. Reset invalidates the borrowed references before releasing the pool. See [GetData](https://learn.microsoft.com/en-us/windows/win32/api/d3d9/nf-d3d9-idirect3dquery9-getdata).

### Geometry and high resolution textures

The following are local tuning choices. All frame budgets derive from the requested refresh rate. These are soft targets. A single driver call may take longer.

- Keep the existing presentation queue and the original vertex and index buffers. Measure DISCARD locks only during active play. A cost strictly above one tenth of a frame, bounded to 250–2,000 µs, permits one spare. Three such overruns among the last eight samples permit a second spare of that type. No FPS or player count alone can allocate a spare.
- Allocate or retire at most one spare per successful presentation. Growth has a 250 ms cooldown per type. Retire spares after three seconds without a late event, on memory pressure or inactivity. Release all on reset. A failed allocation falls back to the current buffer. Total additional capacity is bounded by two 1 MiB vertex buffers and two 2 MiB index buffers. Rotation happens immediately before a DISCARD. NOOVERWRITE appends keep their original target.
- Normal high mip completions share one eighth of a frame, bounded to 250–2,000 µs. After an overrun leave further replacements in their original request slots and rotate the starting slot on the next pump. Keep cancellations, evictions, loading, synchronous drains and low memory paths unblocked. The moving cost estimate also limits issuance. Loading waits round the remaining timeout up to avoid a loop of zero-length waits.

### Reproduction

The historical 547 ms value was a session maximum from automated two-player Kino startup. It did not carry a stack. An instrumented reproduction showed 560.845 ms in Sys_WaitRenderer concurrently with 565.183 ms in RB_Draw3D. Twenty DrawIndexedPrimitive calls above 3 ms totaled 517.154 ms within that same 567.681 ms interval. High CPU-visible API latency can include earlier buffered operations. It does not identify a particular texture or prove shader compilation. See [Direct3D 9 profiling](https://learn.microsoft.com/en-us/windows/win32/direct3d9/accurately-profiling-direct3d-api-calls).

Background QA on one 180 Hz Windows machine used two players, windowed 1920 × 1200 and 8× MSAA. The short FPS and P99 window starts later than the active interval counter. Active sampling begins after 1.5 s and excludes shared pauses. It captures the long first scene interval missed by the short window.

| Map | VSync | FPS | P99 ms | Active peak ms | Renderer wait ms | Limiter ms | Late DISCARDs | Peak spares |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Kino | On | 79.60 | 24.74 | 425 | 416 | 0 | 0/3385 | 0 |
| Kino | Off | 116.02 | 15.46 | 435 | 424 | 0 | 1/4842 | 1 |
| Array | On | 85.06 | 18.11 | 47 | 43 | 0 | 0/3311 | 0 |
| Array | Off | 106.21 | 13.11 | 37 | 33 | 0 | 0/4892 | 0 |

Synced baseline measurements were 81.20 FPS on Kino and 87.66 FPS on Array. The synchronized final samples are slower. The first-scene spike remains. None of the four final sessions read the scene event queries or forced submissions through that path. Other types of queries are excluded. Do not claim an overall speedup from these samples. Recheck in the foreground and correlate first-use draws with a GPU trace.

The mode logs include a peak line with the relative start, interval, render wait and limiter time in integer milliseconds. D3D9 counters aggregate since the last summary. A deferred count records visits to pending jobs, so one request can contribute more than once. There is no per-frame log file write. The CPU, cadence, event and adaptive buffer policy tests in `tools/tests` are standalone C++17 programs. Build with assertions enabled and use Windows for OS-specific tests.

Additional four-player tests used virtual controllers at 1280 × 800 with VSync and no MSAA. The group pause stopped the simulation and resumed when a player returned. Active peaks were 498 ms in Kino and 35 ms in Array. A separate campaign test restored a checkpoint three times. Its peak was 207 ms, with no whole millisecond recorded in either wait counter. The two automatic preferences saves both exceeded 16 ms and the longer one took 50 ms. These results warrant separate investigation. The installer harness passed 34 checks including 14 locale passes.

## Guest input and controller feedback

The runtime uses a separate command queue and scoreboard state for each guest. Run the standalone C++17 test in `tools/tests/guest_pad.cpp` with assertions enabled to check binding parsing, duplicate timestamps, pause suppression, independent score toggles, overlapping motor deadlines, lamp transitions and tick wrap.

The in-game tests use process-local SDL virtual controllers and an isolated profile. On Array and Kino, first open the scoreboard on P2, open it on all guests, release all buttons, click the supported touchpads and release them. Compare the active views at each step. Once the pause test ends, press all four directions in a different order for each guest. Check the accepted commands for each seat, including the host.

| Map | Seats | Guest pads | Guest actions | Extra host actions |
| --- | ---: | --- | ---: | ---: |
| Array | 2 | Xbox Series | 4 | 0 |
| Kino | 2 | Xbox Series | 4 | 0 |
| Array | 3 | DualShock 4 V2, DualSense Edge | 8 | 0 |
| Array | 4 | DualShock 4 V2, DualSense Edge, DualShock 3 | 12 | 0 |
| Kino | 4 | DualShock 4 V2, DualSense Edge, DualShock 3 | 12 | 0 |

The feedback self-test mixes two overlapping events per controller and checks both motors through the SDL callbacks. It checks the colors on the two RGB-capable virtual controllers, including damage, pause, low health and focus loss. The test observed 16 motor writes and 20 LED writes. A callback confirms the software output only. Check vibration strength, color, reconnect behavior and the availability of Share or Create on real hardware over USB and Bluetooth before claiming hardware coverage.

## Controller stress test

The standalone test passed as both x86 and x64. Each run schedules 10,000 overlapping events on four simulated controllers, compares both motor values and their next transition against a 64-bit reference clock, checks duplicate samples, simulates stalls and verifies shutdown after the final event. It also checks that a red flash on one controller leaves the other three colors unchanged. These tests do not measure physical latency.

## Campaign follow-up

Two attempts to start the separate Cuba checkpoint test timed out in Direct3D 9 device creation before the map loaded. Another game was running during both attempts. The cause of the device loss remains unconfirmed. Later, an independent windowed Direct3D 9 device check succeeded and the same Story DLL loaded Cuba, confirmed three consecutive checkpoint restores and shut down normally. This session recorded one 449 ms peak with 442 ms of renderer wait and two preference saves over 16 ms. The longer save lasted 59 ms. The counters do not establish a causal link between the saves and the peak.

## Zombies split-screen game over

The last survivor can have one health point left and still report normal movement when the map announces game over. The two-player Kino reproduction reached that state in two consecutive games. The other view showed the last-stand filter while the remaining player still had full color and a revive marker.

The Story module now uses the server's level-wide `end_game` notification for this transition. A normal down is still local to that player. Once the match ends, the world in each active view is monochrome, the HUD keeps its colors and revive indicators stop. Results use the game's single shared screen. Starting the next map resets the flag. The final Story module was used for the three runs below.

The following runs used the packaged Story module, isolated profiles and process-local virtual controllers. The map logic played through the downs, game over, results and automatic restart. QA sampled all three film saturation channels on each active view and checked the restored midtone setting on restart.

| Map | Players | Resolution | Midtone saturation during play | At game over | On restart |
| --- | ---: | --- | ---: | ---: | ---: |
| Kino der Toten | 2 | 1920 × 1200 | 0.75 | 0.00 | 0.75 |
| Five | 3 | 1280 × 800 | 0.64 | 0.00 | 0.64 |
| Kino der Toten | 4 | 1280 × 720 | 0.75 | 0.00 | 0.75 |

Compare the world separately from the colored HUD. For each view the local CSV reports the percentage of pixels whose highest and lowest RGB components differ by more than five levels in an interior sample. The restart frame can still be fading in, so the reset check uses the renderer settings. In the Five test, both standing players saw a revive indicator when the third player went down. Only complete gameplay and results frames are included in the gallery.

The standalone test in `tools/tests/zm_end.cpp` covers 10,000 reset cycles, unrelated notifications, repeated end events and intermission. All nine native test programs and all 34 installer checks passed. Capturing frames affects timing, so these runs do not establish a frame-rate improvement or cover every map.

[Download and verify the published build](install.md#verify-the-download) · [View the screenshots](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.0.4.md)
