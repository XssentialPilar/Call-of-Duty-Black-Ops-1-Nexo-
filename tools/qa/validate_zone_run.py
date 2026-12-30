"""Verify one complete isolated BO1 session and list unresolved resources by level.

Example: python validate_zone_run.py C:/lab/PlayQA 1234 mp mp_nuked mp_radiation --prefix en
Pass the MP process id, not the launcher's. Use sp for campaign and zombies.
The language prefix must match the actually installed audio/zone files.
"""
import argparse
import json
from pathlib import Path
import re


def check(condition, error):
    if not condition:
        raise ValueError(error)


def review(root, pid, module, maps, prefix, zombie_restart=False, require_resident=False):
    if zombie_restart:
        check(module == "sp" and len(maps) == 2 and maps[0] == maps[1] and
              maps[0].startswith("zombie_"), "restart needs two runs of the same Zombies map")
    root = Path(root)
    bridge = (root / f"puente-{module}.log").read_text(errors="replace").splitlines()
    run = [s.split(" ", 2)[-1] for s in bridge if s.startswith(f"{pid} ")]
    check(run and run[-1] == "shutdown", f"session {pid} did not shut down normally")
    check(not (root / f"assert_{pid}.log").exists() and not (root / "qa-error.log").exists(), "QA failure")
    console = (root / f"BO1 Local/main/console_mp_{pid}.log").read_text(errors="replace").splitlines()
    output = []
    start = 0
    bridge_start = 0
    for level in maps:
        check(re.fullmatch(r"[a-z0-9_]+", level), "unexpected map name")

        def find(pattern, pos):
            for i in range(pos, len(console)):
                if re.match(pattern, console[i]):
                    return i
            raise ValueError(f"missing {pattern} for {level}")

        language = f"{prefix}_{level}"
        loc = find(rf"Loaded fastfile '{re.escape(language)}' in ", start)
        load = find(rf"Loaded fastfile '{level}' in ", start)
        unload = find(rf"Unloaded fastfile '{level}'$", load+1)
        init = find("CL_InitCGame: ", load)
        check(start <= loc < init < unload, f"{level} did not finish initializing in sequence")
        section = "\n".join(console[min(loc, load):unload])
        check("Texture preload stalled" not in section, f"stalled texture load in {level}")
        markers = (f"playing {level} ",) if module == "mp" or level.startswith("zombie_") else ("campaign active",)
        if zombie_restart:
            # The end-of-match probe owns the playback trace during this test.
            # Require a live player, actual results, then live play and a confirmed reset.
            live = re.compile(rf"zm-end [0-9]+ t=[0-9]+ end=0 .*\|1 id0 m0 h[1-9][0-9]* .* {re.escape(level)}/")
            active = next(i for i in range(bridge_start, len(run)) if live.match(run[i]))
        else:
            active = next(i for i in range(bridge_start, len(run)) if run[i].startswith(markers))
        finish = next(i for i in range(active, len(run)) if run[i].startswith("zone "))
        if zombie_restart:
            segment = run[active:finish]
            if not output:
                check(any(line.startswith("zm-end ") and " end=1 |1 id0 m5 " in line
                          for line in segment), "no results state before unloading")
            else:
                check("zm-end reset OK" in segment, "no confirmed restart")
        metrics = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", run[finish])}
        expanded = "budgetBytes" in metrics
        limit = 4096 if "requestedBytes" in metrics else 1536 if expanded else 16
        budget = metrics.get("budgetBytes", 12*1024*1024)
        check(metrics["firstView"] == 1 and
              0 <= metrics["readyHints"] <= metrics["preloadHints"] <= min(limit, metrics["restored"]),
              "invalid first-view readings")
        check(0 <= metrics["hintBytes"] <= budget <= (1024 if "requestedBytes" in metrics else 384)*1024*1024, "zone budget exceeded")
        if "requestedBytes" in metrics:
            check(metrics["hintBytes"] <= metrics["requestedBytes"], "zone byte count inconsistent")
        waits = [line for line in run[bridge_start:finish] if line.startswith("preload ")]
        fence = None
        if waits:
            fence = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", waits[-1])}
            check(fence["pending"] + fence["committed"] <= metrics["preloadHints"],
                  "invalid queue readings")
        if require_resident:
            check(expanded and fence and metrics["preloadHints"] > 0 and
                  fence["pending"] == 0 and fence["committed"] == metrics["preloadHints"] and
                  metrics["readyHints"] == metrics["preloadHints"],
                  f"not all selected textures verified at first view of {level}")
        missing = {}
        for kind, asset in re.findall(r'Could not load (\w+) "([^"\n]+)"', section, re.I):
            missing.setdefault(kind.lower(), set()).add(asset)
        output.append(dict(map=level, zone=console[load], localized=console[loc], init=console[init],
                           texture_metrics=metrics, preload=fence, unresolved={k: sorted(v) for k, v in missing.items()}))
        start, bridge_start = unload + 1, finish + 1
    return output


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("pid", type=int)
    p.add_argument("module", choices=["mp", "sp"])
    p.add_argument("maps", nargs="+")
    p.add_argument("--prefix", required=True)
    p.add_argument("--zombie-restart", action="store_true",
                   help="Validate NEXO_QA_ZM_END. Supply the same Zombies map twice.")
    p.add_argument("--require-resident", action="store_true",
                   help="Require complete preload at both release of the loading screen and first view.")
    print(json.dumps(review(**vars(p.parse_args())), indent=2))
