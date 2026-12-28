[Nexo BO1](../README.md) / [Release 1.1.0](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/release-1.1.0.md) / Verification

# Nexo BO1 1.1.0 · Test coverage

## Package and game runs

The Windows build used the pinned OpenBLOPS-NX revision and 29 ordered patches. The SHA-256 digests of the launcher and both modules in the test installation matched the release build. The following game runs used virtual SDL controllers on Windows at 1920 × 1200. [Full frames](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.1.0.md).

| Scenario | Observed result |
| --- | --- |
| Domination, Nuketown | Four local players on P1's team, one friendly and four opposing Hardened bots. Eight consecutive roster samples agreed with the server. P2–P4 opened and released their scoreboards and completed the D-pad sequence. |
| Zombies, Kino der Toten | Two players. P2 opened the scoreboard while P1 retained a gameplay view, returned to the HUD and completed the D-pad sequence. |
| Solo, Kino der Toten | Three Veteran bots joined as Nikolai Belinski, Takeo Masaki and Edward Richtofen. Three runs recorded movement and kills. Two recorded recoveries of P1 during assistance. |

The optional Solo tactics check requires a knife decision, a friendly crossing the line of fire, formation movement, evasion and multiple targets **in one match**. The first two release runs lacked a recorded hold. The third recorded holds but lacked a knife decision. Together the runs exercised both decisions. An earlier Kino run passed the combined check. An earlier Five run recorded two Regular companions and a recovery. Maps and early-round encounters affect these results. The AI relies on map navigation and has no purchase or quest planner.

## Guest radar

The test server supplied normal Spy Plane, fast Spy Plane, Blackbird and off states through the local game snapshots. The test bypassed earning streaks. The [trace checker](../tools/tests/check_guest_radar.py) requires the complete sequence, nonempty snapshots, advancing sweeps, zero residual progress and retained HUD text after the guest actions.

| Player | Normal | Fast | Blackbird | Final progress | Final text count |
| --- | ---: | ---: | ---: | ---: | ---: |
| P2 | 0.125 | 0.250 | 0.125 | 0 | 9 |
| P3 | 0.125 | 0.250 | 0.125 | 0 | 9 |
| P4 | 0.125 | 0.250 | 0.125 | 0 | 9 |

Values are median fractions of a sweep per sample, approximately 500 ms apart. The test measures the clock and state transitions. [Nuketown capture](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/media/v110/mp-hud.webp). Live activation of every killstreak, enemy-team counter-spy effects, deployable sensors and every combination of vehicle, equipment, perk and game mode remain outside this test.

## HUD rendering

The renderer logged a 512 × 1024 game font page filtered to 1024 × 2048, a 16 × 16 firing marker filtered to 32 × 32 and the new Revive artwork at 90 pixels. The four SVG/PNG pairs have separate [artwork previews](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.1.0.md#hud-artwork). The gallery's 28 lossless game frames and 14 installer frames were decoded and compared with their sources in RGB.

The SMAA-inspired pass operates on selected textures. It does not apply full-screen SMAA. The native cache accepts up to 80 small HUD textures and six font pages. Eligible textures must use a supported material and managed 2D image. Other assets retain the game's own rendering. Final sharpness depends on the source, viewport and output scaling. Tests sampled specific sizes and scenes.

## Loading

The four-seat run logged 94 of 94 eligible effect cache hits. The initial mip path skipped 898,859,008 bytes of uncompressed payload across 1,918 requests. The first Solo run recorded 140 of 140 effect cache hits. The counters measure requests. Physical disk traffic and GPU residency depend on compression, the OS cache and the driver.

Earlier development runs measured 8.69 seconds from Multiplayer boot to ready in the baseline and 5.00–5.12 seconds in three modified four-player Domination runs at 1280 × 800. OS cache and background load can affect the comparison. A separate sample measured 17.50 ms at the 95th percentile versus 13.28 ms in the baseline. The measurements support shorter loads in those runs. Frame pacing still needs broader testing.

## Displays, audio and input

Earlier tests in this release cycle used a laptop display and a Samsung TV in extended mode, with the default Realtek headphones and HDMI playback. [Monitor and TV frames](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/dcb97008b2ac2b5acf617ad2dd907bbdcbd69f72/docs/gallery-1.1.0.md#two-displays). Earlier two- and four-seat Multiplayer runs kept the group across a map change to Array.

The [distance checker](../tools/tests/check_player_distance.py) passed on both recorded mixer traces. Each trace covered nine sound cases at five positions for two listeners, 90 measurements per mode. One live grenade produced a direct gain of 0.818 at 228 game units and 0.082 at 2,250 units on the second output. These are internal mixer values. They do not measure room volume, TV processing or subjective loudness.

Virtual input tests exercised left and right channel isolation, simultaneous effects, expiry and reset. Physical motor intensity and trigger feel vary with the controller, connection and driver.

## Build and installer

- 13 standalone C++ programs on x86 and x64, 26 successful runs.
- 14 language catalogs, 88 entries per catalog.
- 34 installer checks in a disposable test installation. Coverage included Steam paths, a separate launcher, custom executable names, interrupted copy and rollback, repeat installation, exact restoration, damaged dependency rejection and live language changes.
- [Build and test instructions](build.md) · [Published installer checksum](install.md#verify-the-download).
