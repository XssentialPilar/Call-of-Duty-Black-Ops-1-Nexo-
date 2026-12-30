"""Compare captured successful DX9 primary presents over matching replay windows."""
import argparse
import json
import math
import statistics
from pathlib import Path


def sample(file):
    lines = file.read_text(encoding='ascii').splitlines()
    hz, first, elapsed, width, height = map(int, lines[0].split(','))
    ticks = list(map(int, lines[1:]))
    if not (hz > 0 and 35000 <= elapsed < 35250 and 2 <= len(ticks) < 65536):
        raise ValueError(f'incomplete capture: {file}')
    times = sorted((b - a) * 1000 / hz for a, b in zip(ticks, ticks[1:]))
    if times[0] <= 0 or abs(sum(times) - 25000) > 300:
        raise ValueError(f'invalid capture duration: {file}')
    return (first, width, height), times


def stats(times):
    times = sorted(times)
    n = len(times)
    slow = math.ceil(n / 100)
    return dict(intervals=n, seconds=sum(times) / 1000, fps=1000 / statistics.mean(times),
                mean_ms=statistics.mean(times), p99_ms=times[math.ceil(.99 * n) - 1],
                slowest_percent_fps=1000 / statistics.mean(times[-slow:]),
                over_25ms=sum(ms > 25 for ms in times), over_50ms=sum(ms > 50 for ms in times),
                maximum_ms=times[-1])


def compare(before, after):
    if not before or len(before) != len(after):
        raise ValueError('equal non-empty trial sets required')
    if len({p.resolve() for p in before + after}) != len(before + after):
        raise ValueError('a trial cannot be counted twice')
    output = {}
    signature = None
    for label, files in [('before', before), ('after', after)]:
        trials, total = [], []
        for file in files:
            spec, times = sample(file)
            if signature and signature != spec:
                raise ValueError(f'different replay start or resolution: {file}')
            signature = spec
            total.extend(times)
            trials.append(dict(file=file.name, **stats(times)))
        output[label] = dict(trials=trials, pooled=stats(total),
                             median_fps=statistics.median(t['fps'] for t in trials))
    output['first_snapshot_ms'], output['width'], output['height'] = signature
    output['pooled_fps_delta_pct'] = 100 * (output['after']['pooled']['fps'] /
                                             output['before']['pooled']['fps'] - 1)
    return output


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--before', nargs='+', type=Path, required=True)
    cli.add_argument('--after', nargs='+', type=Path, required=True)
    args = cli.parse_args()
    print(json.dumps(compare(args.before, args.after), indent=2))
