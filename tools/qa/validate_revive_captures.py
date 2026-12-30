"""Verify NEXO_QA_REVIVE captures from a complete, isolated language sweep.

Classify the glyph pixels, not the menu label or the renderer's resource log.
Compare the restored language again after cycling the cache. Requires Pillow
and NumPy. Input images and the game's source art are read-only.
"""
from pathlib import Path
import argparse
import numpy as np
from PIL import Image

ART = Path(__file__).resolve().parents[2] / "engine/overlay/src/win32/bo1_hud"
TAGS = {"english": "", "french": "fr", "german": "de", "italian": "it",
        "russian": "ru", "polish": "pl", "korean": "ko", "japanese": "ja",
        "pt-BR": "pt-BR", "tr": "tr", "nl": "nl", "uk": "uk",
        "zh-CN": "zh-CN", "spanish-419": "es-419"}


def pixels(path):
    with Image.open(path) as img:
        return np.asarray(img)[:, :, 1].astype(float)


def reference(tag):
    suffix = "_" + tag if tag else ""
    plane = pixels(ART / f"waypoint_revive{suffix}.png")
    return plane.reshape(128, 2, 128, 2).mean(axis=(1, 3))


def check(folder, pid):
    refs = {name: reference(tag) for name, tag in TAGS.items()}
    shots = sorted(folder.glob(f"menu-{pid}-revive_*.png"))
    assert len(shots) == len(refs) + 1, (pid, len(shots))
    seen = set()
    weakest = 1.0
    count = 0
    for path in shots:
        _, page, name = path.stem.split("_")
        if page != "20":
            assert name not in seen, name
            seen.add(name)
        else:
            assert seen == set(TAGS) and name in seen
        frame = pixels(path)
        start = 40
        for size in (24, 32, 48, 64, 128):
            # Only the top lettering differs. Ignore the shared arrow.
            h = round(size * .43)
            sample = frame[40:40+h, start:start+size]
            start += size + 12
            assert np.std(sample) > 18, (name, size, "empty marker")
            y = np.arange(128) * size // 128
            yy = y[y < h]
            data = sample[np.ix_(yy, y)]
            scores = {key: np.corrcoef(data.flatten(), ref[:len(yy)].flatten())[0, 1]
                      for key, ref in refs.items()}
            winner = max(scores, key=scores.get)
            assert winner == name and scores[name] > .4, (page, name, winner, size, scores[name])
            weakest = min(weakest, scores[name])
            count += 1
    assert seen == set(TAGS) and "_20_" in shots[-1].name
    print(f"PASS {pid}  {count} marker comparisons  min correlation {weakest:.3f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("pid", nargs="+", type=int)
    args = parser.parse_args()
    for pid in args.pid:
        check(args.folder, pid)
