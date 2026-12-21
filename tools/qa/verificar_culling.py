"""Comprueba el descarte y las sombras de invitados quietos durante un giro de J1.

    python -B verificar_culling.py QA-mp-host-HHMMSS QA-zm-host-HHMMSS --ads
    python -B verificar_culling.py QA-mp-host-HHMMSS --vistas 4 --json

Activar NEXO_QA_SHADOWS=1 y NEXO_QA_GRAPHICS=1. Con NEXO_QA_ADS=1 usar
--ads para exigir la telemetría de giro del juego y comparar el mismo FOV.
Los recuentos corresponden al envío de geometría a la GPU, no a los píxeles.
El regreso a la sala termina la medición visual y requiere confirmación antes
del cierre normal del proceso.
"""
import argparse
from dataclasses import dataclass
import itertools
import json
import math
from pathlib import Path
import re
import sys


NUM = r"-?\d+(?:\.\d+)?"
VEC = rf"({NUM},{NUM},{NUM})"
CULL = re.compile(rf"GFX cull view=(\d+) frame=(\d+) xyz={VEC} dir={VEC} "
                  rf"planes=(\d+,\d+,\d+) reach=({NUM})")
SHADOW = re.compile(r"GFX shadows view=(\d+) frame=(\d+) rect=(\d+,\d+,\d+x\d+) "
                    r"sun=(\d+) size=(\d+) near=(\d+) far=(\d+) spots=(\d+) tile=(\d+) casters=(\d+)")
ADS = re.compile(rf"ADS t=\d+ slot=(\d+) view=(\d+) ps={NUM} fov=({NUM}) .* yaw=({NUM})")
ROUTE = re.compile(r"Routing J(\d+) .* total=(\d+) rect=(\d+,\d+,\d+),(\d+)\b")


@dataclass(frozen=True)
class Camera:
    ms: float
    frame: int
    xyz: tuple
    direction: tuple
    planes: tuple
    reach: float

    @property
    def yaw(self):
        return math.degrees(math.atan2(self.direction[1], self.direction[0]))


@dataclass(frozen=True)
class Shadow:
    frame: int
    near: int
    far: int
    spots: int
    casters: int


def check(ok, message):
    if not ok:
        raise ValueError(message)


def read_log(folder, expected):
    for pattern in ("qa-error.log", "assert_*.log", "crash*.log", "*.dmp"):
        check(not any(folder.glob(pattern)), f"se detectó un archivo de error {pattern}")
    mp = (folder / "puente-mp.log").is_file()
    log = folder / ("puente-mp.log" if mp else "puente-sp.log")
    text = log.read_text(encoding="utf-8", errors="replace")
    events = re.findall(r"^(\d+) (\d+(?:\.\d+)?) (.+)$", text, re.M)
    check(len({pid for pid, _, _ in events}) == 1, "se requiere una única ejecución")
    # Al volver a la sala puede reaparecer el visor único con el mapa aún
    # cargado. Comprobar primero el resultado de la ejecución completa.
    stops = [k for k, (_, _, e) in enumerate(events) if e == "shutdown"]
    check(len(stops) == 1, "falta un cierre normal único")
    requests = [k for k, (_, _, e) in enumerate(events) if e == "LAN returning to lobby"]
    returns = [k for k, (_, _, e) in enumerate(events) if e == "LAN lobby return PASS"]
    if requests or returns:
        check(len(requests) == len(returns) == 1 and requests[0] < returns[0] < stops[0],
              "retorno a sala incompleto o fuera de orden, se requiere LAN lobby return PASS")
    check(not re.search(r"Shadow mode=base\b|D3D9 events .*failed=[1-9]|Fatal Error|"
                        r"Invalid per-view shadow tile|Missing split sun frustum|"
                        r"Split lighting or LOD origin differs", text), "fallo gráfico o modo base")
    routes = {}
    total = None
    playing = []
    live = False
    for _, ms, event in events[:requests[0] if requests else stops[0]]:
        if m := ROUTE.match(event):
            idx, count = int(m[1]) - 1, int(m[2])
            rect = f"{m[3]}x{m[4]}"
            check(total in (None, count) and routes.setdefault(idx, rect) == rect,
                  "distribución de visores variable")
            total = count
        if re.match(r"LAN playing slot=0 health=[1-9]\d* type=0\b|"
                    r"MP simultaneous simul_play12 .*p1=1 p2=1\b", event):
            live = True
        if live and event.startswith(("play intervals=", "saving exit")):
            break
        if live:
            playing.append((float(ms), event))
    check(playing, "falta la aparición en partida")
    check(total in (2, 3, 4) and set(routes) == set(range(total)) and len(set(routes.values())) == total,
          "faltan visores locales distintos en Routing J")
    check(expected is None or expected == total, f"se esperaban {expected} vistas y hay {total}")
    return "MP" if mp else "ZM", routes, playing


def parse(mode, routes, events):
    cams = [[] for _ in routes]
    draws = [{} for _ in routes]
    ads = [[] for _ in routes]
    sizes = set()
    for ms, event in events:
        if not event.startswith(("GFX cull ", "GFX shadows ", "ADS t=")):
            continue
        m = CULL.fullmatch(event) or SHADOW.fullmatch(event) or ADS.fullmatch(event)
        check(m, f"formato incorrecto en {event}")
        i, frame = int(m[1]), int(m[2])
        check(i in routes, f"visor desconocido en {event}")
        if m.re is ADS:
            check(i == frame and i > 0, f"asignación ADS incorrecta en {event}")
            ads[i].append((ms, float(m[3]), float(m[4])))
        elif m.re is CULL:
            xyz, direction = [tuple(map(float, v.split(","))) for v in (m[3], m[4])]
            planes = tuple(map(int, m[5].split(",")))
            reach = float(m[6])
            check(abs(math.hypot(*direction) - 1.0) < 0.005 and all(math.isfinite(x) for x in xyz),
                  f"cámara inválida en {event}")
            check(all(1 <= p <= 14 for p in planes) and math.isfinite(reach) and reach > 0,
                  f"faltan planos o alcance solar en {event}")
            check(not cams[i] or cams[i][-1].frame < frame, f"orden de descarte incorrecto en {event}")
            cams[i].append(Camera(ms, frame, xyz, direction, planes, reach))
        else:
            sun, size, near, far, spots, tile, casters = map(int, m.groups()[3:])
            check(routes[i] == m[3] and sun == 1 and size in (512, 1024),
                  f"visor o atlas solar inválido en {event}")
            check(spots <= 4 and (tile == 512 if spots else tile == casters == 0),
                  f"atlas de focos incoherente en {event}")
            check(not draws[i] or frame > next(reversed(draws[i])), f"orden de dibujos incorrecto en {event}")
            if i:
                check(near and far, f"J{i+1} perdió una cascada solar en {event}")
                if mode == "ZM":
                    check(spots and casters, f"J{i+1} perdió los focos del inicio de Kino en {event}")
            sizes.add(size)
            draws[i][frame] = Shadow(frame, near, far, spots, casters)
    check(len(sizes) == 1, "faltan sombras o cambió el tamaño del atlas")
    for i in routes:
        check(len(cams[i]) >= 2, f"faltan muestras GFX cull de J{i+1} durante la partida")
        check(len(draws[i]) >= 2 and any(d.near and d.far for d in draws[i].values()),
              f"faltan muestras GFX shadows de J{i+1} con ambas cascadas")
    return cams, draws, ads


def angle(a, b):
    return abs((a - b + 180) % 360 - 180)


def verify(folder, expected, require_ads):
    mode, routes, events = read_log(folder, expected)
    cams, draws, ads = parse(mode, routes, events)
    output = []
    for i in routes:
        common = [c for c in cams[i] if c.frame in draws[i]]
        # En ZM la traza de J1 ya cuenta fotogramas antes de dividir la
        # pantalla. No atribuir a su cámara un dibujo de otro fotograma.
        summary = dict(jugador=i+1, cull=len(cams[i]), sombras=len(draws[i]), coincidencias=len(common),
                       planos_minimos=[min(p) for p in zip(*(c.planes for c in cams[i]))])
        for field in ("near", "far", "spots", "casters"):
            values = [getattr(d, field) for d in draws[i].values()]
            summary[field] = [min(values), max(values)]
        output.append(summary)
        if not i:
            continue
        check(len(common) >= 2, f"J{i+1} sin pares de descarte y dibujo del mismo fotograma")
        lo, hi = common[0].frame, common[-1].frame
        check([c.frame for c in cams[i] if lo <= c.frame <= hi] == [f for f in draws[i] if lo <= f <= hi],
              f"J{i+1} tiene muestras intermedias sin pareja")
        controls = []
        for cam in common:
            if require_ads:
                check(ads[i], f"falta la traza ADS de J{i+1}, activar NEXO_QA_ADS=1")
                ms, fov, yaw = min(ads[i], key=lambda a: abs(a[0] - cam.ms))
                if abs(ms - cam.ms) > 200:
                    continue
            else:
                host = min(cams[0], key=lambda c: abs(c.frame - cam.frame))
                if abs(host.frame - cam.frame) > 45:
                    continue
                fov, yaw = None, host.yaw
            controls.append((cam, fov, yaw))
        candidates = []
        for (a, fa, ya), (b, fb, yb) in itertools.combinations(controls, 2):
            if math.dist(a.xyz, b.xyz) > 8 or math.dist(a.direction, b.direction) > 0.055:
                continue
            if require_ads and abs(fa - fb) > 0.5:
                continue
            candidates.append((angle(ya, yb), a.frame, b.frame))
        check(candidates, f"J{i+1} sin dos muestras comparables con cámara quieta")
        turn, before, after = max(candidates)
        check(turn >= 90, f"J{i+1} sin giro verificable de J1 de al menos 90 grados, máximo {turn:.1f}")
        summary.update(giro_J1=round(turn, 1), fotogramas=[before, after])
    return dict(prueba=folder.name, modo=mode, giro="ADS" if require_ads else "GFX cull cercano", vistas=output)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("carpetas", type=Path, nargs="+")
    parser.add_argument("--vistas", "--views", type=int, choices=(2, 3, 4))
    parser.add_argument("--ads", action="store_true", help="Usar yaw de ADS en vez del muestreo de J1 cada 90 fotogramas")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    reports = []
    for folder in args.carpetas:
        try:
            reports.append(verify(folder, args.vistas, args.ads))
        except (OSError, ValueError) as exc:
            print(f"ERROR en {folder.name} - {exc}", file=sys.stderr)
            return 1
    if args.json:
        print(json.dumps(reports, indent=2))
    else:
        for report in reports:
            print(f"OK {report['prueba']} {report['modo']} giro por {report['giro']}")
            for v in report["vistas"]:
                turn = f" giro J1 {v['giro_J1']} grados en {v['fotogramas']}" if "giro_J1" in v else ""
                print(f"  J{v['jugador']} descarte/dibujo {v['cull']}/{v['sombras']} "
                      f"pares {v['coincidencias']} planos mínimos {v['planos_minimos']} "
                      f"near {v['near']} far {v['far']} focos {v['spots']} casters {v['casters']}{turn}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
