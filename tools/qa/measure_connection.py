"""Compare encrypted LAN and legacy local-only ICE sessions. Times include both clients and OS scheduling."""
import argparse
import json
from pathlib import Path
import statistics
import tempfile
import time

import validate_secure_lan as qa


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk", type=Path)
    p.add_argument("--client", type=Path, help="Override the candidate src/client directory")
    p.add_argument("--reference", type=Path, help="Alternate trials with this reference src/client")
    p.add_argument("--trials", type=int, default=5)
    p.add_argument("--json", required=True, type=Path)
    p.add_argument("--idle", type=Path, help="Optionally wait for a local QA completion marker")
    a = p.parse_args()
    if not 1 <= a.trials <= 15:
        p.error("Use 1 to 15 trials")
    sources = {"candidate": a.client.resolve() if a.client else qa.CLIENT}
    if a.reference:
        sources["reference"] = a.reference.resolve()
    with tempfile.TemporaryDirectory(prefix="nexo-bench-") as td:
        work = Path(td)
        env = qa.compiler_environment(work, None)
        for key in list(env):
            if key.startswith("NEXO_TEST_"):
                env.pop(key)
        env.update(BO1_N4_QA="1", NEXO_QA_LAN="MP", NEXO_TEST_GAME_TIMER="1")
        binaries = {}
        for version, client in sources.items():
            qa.CLIENT = client
            build = work / version
            build.mkdir()
            binaries[version] = qa.compile_fixture(build, a.sdk.resolve(), env, "MP", legacy_local=True)
        if a.idle:
            deadline = time.monotonic() + 300
            while not a.idle.is_file():
                if time.monotonic() >= deadline:
                    raise TimeoutError("Waiting for other tests to finish")
                time.sleep(0.5)
        rows = {v: {"LAN": [], "ICE": []} for v in sources}
        for i in range(a.trials):
            order = list(binaries)
            if i % 2:
                order.reverse()
            for v in order:
                binary = binaries[v]
                for name, result in (
                    ("LAN", qa.session(binary, env, "open", 1)),
                    ("ICE", qa.direct(binary, env, "ice-shared-long", 1)),
                ):
                    g = result["guests"][0]
                    if len(g["rtt_us"]) != 48:
                        raise RuntimeError("Incomplete echo set")
                    rows[v][name].append(g)
        a.json.write_text(json.dumps(rows, indent=2), encoding="utf8")
        for v in sources:
            for name, samples in rows[v].items():
                rtts = sorted(t for item in samples for t in item["rtt_us"])
                print(v, name, "runs", len(samples), "first_reply_ms", [g["first_reply_ms"] for g in samples],
                      "verified_ms", [g.get("verified_ms") for g in samples],
                      "rtt_us median", statistics.median(rtts), "p95", rtts[(95*len(rtts)-1)//100])


if __name__ == "__main__":
    main()
