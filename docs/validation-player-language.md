# Player, progression and language checks

Use a disposable Windows profile and a separate game folder for engine tests. The tests below do not require a live account, a public lobby or edits to the player's saves.

## Reproducible checks

Run these commands from the repository root in a Windows developer shell. Set `$src` to the expanded, patched engine's `src` directory and `$scripts` to a private directory containing the six local PC script inputs. The latter are named `_rank.gsc.qa`, `_persistence.gsc.qa`, `_globallogic_score.gsc.qa`, `_challenges.gsc.qa`, `_medals.gsc.qa` and `_globallogic.gsc.qa`. They are not bundled.

```powershell
python -B tools/qa/validate_language_packs.py $src
clang++ -std=c++20 -I $src tools/tests/mp_script_events.cpp -o mp_script_events.exe
./mp_script_events.exe $scripts
clang++ -std=c++20 tools/tests/language_events.cpp -o language_events.exe
./language_events.exe
clang++ -std=c++20 tools/tests/match_progress.cpp -o match_progress.exe
./match_progress.exe
python -B tools/qa/validate_campaign_disk.py $src
python -B tools/qa/validate_campaign_continue.py $src
```

The script check exercises the same adapter used by the game. It checks that client input, ineligible matches and unknown source signatures pass through unchanged. It checks the placement edit's boundaries and verifies that reward and threshold references survive adaptation. It cannot count earned rewards in a running match.

The language check creates temporary compressed test data. It checks live lookup, independent preferences, a missing voice line, subtitle-only data, a truncated package, file locking, backup and removal between scan and save. Voice inventory is simulated in this test. Confirm actual playback and font coverage with two complete installed language packs.

## Engine checks

- Open Settings in both modes. Navigate to Player and Language, check the last row and return using the controller. An English-only installation should offer only English in all three lists.
- With Unlock All off, check that an ineligible profile cannot select Face Paint. With it on, navigate by keyboard, mouse and D-pad. The preview must change without changing the equipped item or debiting CP.
- Host a private MP game. Check that both teams have spawned and all six scripts have loaded. Reach the scoreboard and exit cleanly. A player with no score must not earn a placement solely by occupying a slot.
- Reopen MP and compare XP, CP, tiers and Pro flags with the previous valid profile. In the isolated test, a controlled event and milestone moved the profile from 500 XP and 1,040 CP to 2,600 XP and 2,250 CP. Three tested tier flags survived restart. The controlled event generator was removed before packaging.
- Test fallback only on disposable copies. Save both generations separately, change a byte in the newer copy and reopen MP. Confirm the older record loads and the next save replaces the damaged copy. Also test simultaneous local profile updates and rejection when both protected records are invalid.

Full remote challenge parity, service-backed contracts, individual completion of every milestone, physical controller coverage and multilingual voice playback remain outside the verified results.
