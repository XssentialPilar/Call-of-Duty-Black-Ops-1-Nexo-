# Nexo BO1 · Solo teammates

[Player guide](play.md) · [Solo lobby and scoreboard](gallery-1.1.0.md#zombies-solo) · [Test coverage](validation-1.1.0.md)

## Play

Open Zombies → Solo → AI Survivors. Switch Bots on, set Count to one, two or three, and select Recruit, Regular, Hardened or Veteran. Left and right change the focused row. Back returns to the Solo lobby. Choose a map and start the match. Switching Bots off keeps the original Solo start path. Dead Ops Arcade keeps its own rules.

The roster previews available seats. The map assigns each body during spawn. When a body or attachment identifies a character, the server uses that name in gameplay, on the scoreboard and during rescues. An unknown costume gets a numbered Survivor label. The host keeps the profile name.

## Runtime

One human viewport stays active. The local Zombies server uses MP test clients and the existing movement, navigation, weapon, reload and sight routines. It checks the selected map, local game state and active human seat before admission. Adding all selected companions before round initialization lets the map apply its cooperative rules. Solo with AI can therefore play differently from lone Solo, including revives.

The four levels use the MP difficulty keys `easy`, `normal`, `hard` and `fu`. Skill affects reaction time, tracking speed, scan rate, fire cadence, target sharing and spacing. A survivor can follow the moving leader, seek a flank around a stationary leader, move away from nearby threats or help a downed teammate. A short range knife attack depends on facing, health, melee damage, group pressure and loaded ammunition. Friendly bodies crossing the line of fire suppress shots. The regular engine still handles weapon damage and collisions.

The decisions run on the server. Companion input never reserves a physical controller. The AI depends on each map's navigation and does not have a purchase planner or scripted quest walkthrough. Early-round play on Kino and Five is the current validation scope.

## Checks

Build `tools/tests/survivors.cpp` with C++17 and assertions enabled. It checks the cast, tactics, timing, overlapping controller signals and streaming limits. Run `tools/tests/check_survivors.py` on an isolated QA session log. The default scenario expects three Veteran companions in Kino and a successful rescue of the host. Add `--map kino --tactics` to require model-derived names, separate targets, melee, a friendly-fire hold, formation and evasive movement. For two Regular companions on Five use `--map five --count 2 --skill normal --rescue any`.

The test looks for a medic using the map's revive tool and a patient returning from one health to full health within five seconds. Samples establish a recovery during an observed assist. Several nearby teammates can change roles between samples. The counters for shots and melee record input decisions, not confirmed hits.
