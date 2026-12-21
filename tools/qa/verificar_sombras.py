"""Verifica las trazas de NEXO_QA_SHADOWS=1 y NEXO_QA_GRAPHICS=1.

    python verificar_sombras.py QA-zm-host-153848 QA-zm-client-153855
    python verificar_sombras.py QA-mp-sim-1d1dea0e
    python verificar_sombras.py QA-mp-host-HHMMSS --vistas 4 --json

La selección simultánea breve puede finalizar entre dos muestras del motor,
que registra cada 90 fotogramas por cámara. --solo-juego pide pruebas posteriores
a la aparición de ambos. Las pruebas LAN y MP prolongadas siempre lo exigen.
Si se solicita volver a la sala, el juego termina de medirse al pedir el
retorno y la confirmación de la sala se verifica antes del cierre normal.
"""
import argparse
import json
from pathlib import Path
import re
import sys


SOMBRA = re.compile(
    r"GFX shadows view=(\d+) frame=(\d+) rect=(\d+,\d+,\d+x\d+) "
    r"sun=(\d+) size=(\d+) near=(\d+) far=(\d+) spots=(\d+) tile=(\d+) casters=(\d+)\b"
)
PASE = re.compile(r"GFX pass=(\d+,\d+,\d+x\d+) .*?\bshadow=(\d+)\b")
RUTA = re.compile(r"Routing J(\d+) .*?total=(\d+) rect=(\d+,\d+,\d+),(\d+)\b")
MAPA = re.compile(r"GFX world=(\w+)\b|GFX exposure=(\w+)\.xpo client=0 .*?\bloaded=1\b")


def exigir(ok, mensaje):
    if not ok:
        raise ValueError(mensaje)


def buscar(eventos, patron, desde=0):
    return next((i for i in range(desde, len(eventos)) if re.match(patron, eventos[i])), None)


def leer(raiz):
    exigir(raiz.is_dir(), "se requiere una carpeta QA")
    for patron in ("qa-error.log", "assert_*.log", "crash*.log", "*.dmp"):
        archivo = next(raiz.glob(patron), None)
        if archivo:
            raise ValueError(f"la prueba dejó {archivo.name}")
    # El selector de modos abre SP antes de lanzar MP. Su sala no es una
    # vista de Nuketown y sus focos no cuentan como sombras de la partida.
    mp = (raiz / "puente-mp.log").is_file()
    traza = raiz / ("puente-mp.log" if mp else "puente-sp.log")
    texto = traza.read_text(encoding="utf-8", errors="replace")
    filas = re.findall(r"^(\d+) \d+(?:\.\d+)? (.+)$", texto, re.M)
    exigir(len({p for p, _ in filas}) == 1, "falta una ejecución única en la traza")
    eventos = [msg for _, msg in filas]
    fallo = buscar(eventos, r"(?:QA launch .* failed|D3D9 events .*failed=[1-9]|"
                            r"Invalid per-view shadow tile|Fatal Error|Shadow mode=base\b)")
    if fallo is not None:
        raise ValueError(eventos[fallo])
    # Después del retorno puede reaparecer un solo visor a pantalla completa
    # antes de recargar el mapa del menú. Comprobar el cierre en la traza entera.
    exigir(eventos.count("shutdown") == 1, "falta un cierre normal único")
    cierre = eventos.index("shutdown")
    solicitudes = [i for i, e in enumerate(eventos) if e == "LAN returning to lobby"]
    confirmaciones = [i for i, e in enumerate(eventos) if e == "LAN lobby return PASS"]
    if solicitudes or confirmaciones:
        exigir(len(solicitudes) == len(confirmaciones) == 1 and solicitudes[0] < confirmaciones[0] < cierre,
               "retorno a sala incompleto o fuera de orden, se requiere LAN lobby return PASS")
    eventos = eventos[:solicitudes[0] if solicitudes else cierre]
    perfil = re.findall(r"D3D9 hz=\d+ .*?\bsize=(\d+)x(\d+)", "\n".join(eventos))
    exigir(len(set(perfil)) == 1, "resolución D3D9 ausente o variable")
    ancho, alto = map(int, perfil[0])
    mapa = "mp_nuked" if mp else "zombie_theater"
    mundos = [(i, m[1] or m[2]) for i, ev in enumerate(eventos) if (m := MAPA.match(ev))]
    indices = [i for i, nombre in mundos if nombre == mapa]
    exigir(indices, f"falta la carga de {mapa}")
    inicio = indices[0]
    fin = next((i for i, otro in mundos if i > inicio and otro != mapa), len(eventos))
    eventos = eventos[inicio:fin]
    salida = buscar(eventos, r"(?:play intervals=|saving exit|shutdown)")
    return mapa, ancho, alto, eventos[:salida]


def ventanas(eventos, mapa, solo_juego):
    simultanea = buscar(eventos, r"MP simultaneous ") is not None
    if simultanea:
        exigir(mapa == "mp_nuked", "prueba simultánea fuera de Nuketown")
        equipos = buscar(eventos, r"MP simultaneous simul_teams ")
        vivos = buscar(eventos, r"MP simultaneous simul_play12 .*p1=1 p2=1\b")
        final = buscar(eventos, r"MP simultaneous PASS .*p1=1 p2=1\b")
        exigir(None not in (equipos, vivos, final) and equipos < vivos < final,
               "selección simultánea incompleta")
        prolongada = buscar(eventos, r"LAN sample |Shadow mode=enabled\b") is not None
        return "MP simultáneo", vivos if solo_juego or prolongada else equipos, vivos, 2
    control = buscar(eventos, r"LAN control restored slot=\d+ .*health=[1-9]\d*\b")
    vivos = buscar(eventos, r"LAN playing slot=\d+ health=[1-9]\d* type=0\b")
    exigir(control is not None and vivos is not None and control < vivos, "falta la aparición en LAN")
    host = buscar(eventos, r"LAN playing (accepting|refusing) joins") is not None
    return ("LAN anfitrión" if host else "LAN cliente"), vivos, vivos, (3 if host and mapa == "zombie_theater" else 1)


def rectangulos(eventos, ancho, alto, cantidad):
    rutas = {}
    for ev in eventos:
        m = RUTA.match(ev)
        if not m:
            continue
        i = int(m[1])-1
        exigir(int(m[2]) == cantidad and 0 <= i < cantidad, f"distribución inesperada en {ev}")
        rect = f"{m[3]}x{m[4]}"
        exigir(rutas.setdefault(i, rect) == rect, f"el visor J{i+1} cambió durante la prueba")
    if not rutas and cantidad == 1:
        rutas[0] = f"0,0,{ancho}x{alto}"
    exigir(set(rutas) == set(range(cantidad)), "faltan rectángulos de cámara en Routing J")
    usados = []
    for i, rect in rutas.items():
        x, y, w, h = map(int, re.split("[,x]", rect))
        exigir(w and h and x+w <= ancho and y+h <= alto, f"visor J{i+1} fuera de pantalla")
        for a, b, c, d in usados:
            exigir(x+w <= a or y+h <= b or x >= c or y >= d, "los visores se superponen")
        usados.append((x, y, x+w, y+h))
    return rutas


def verificar(raiz, vistas=None, solo_juego=False):
    mapa, ancho, alto, eventos = leer(raiz)
    tipo, inicio, vivos, recomendadas = ventanas(eventos, mapa, solo_juego)
    n = vistas or recomendadas
    rutas = rectangulos(eventos, ancho, alto, n)
    por_rect = {rect: i for i, rect in rutas.items()}
    muestras = [[] for _ in range(n)]
    pases = [[] for _ in range(n)]
    for pos, ev in enumerate(eventos[inicio:], inicio):
        if ev.startswith("GFX pass="):
            m = PASE.match(ev)
            exigir(m and m[1] in por_rect and m[2] == "1", f"pase de cámara sin sombras o incorrecto en {ev}")
            pases[por_rect[m[1]]].append(pos)
        if not ev.startswith("GFX shadows"):
            continue
        m = SOMBRA.match(ev)
        exigir(m, f"formato de sombras incorrecto en {ev}")
        i, frame = int(m[1]), int(m[2])
        exigir(rutas.get(i) == m[3], f"índice o visor incorrecto en {ev}")
        sun, size, near, far, spots, tile, casters = map(int, m.groups()[3:])
        exigir(sun == 1 and (size == 1024 or (ancho <= 1024 and size == 512)),
               f"atlas solar inválido en {ev}")
        exigir(spots <= 4 and (tile == 512 if spots else tile == casters == 0),
               f"atlas de focos incoherente en {ev}")
        exigir(not muestras[i] or frame > muestras[i][-1]["frame"], f"fotograma repetido o atrasado en {ev}")
        muestras[i].append(dict(frame=frame, size=size, near=near, far=far, spots=spots,
                                tile=tile, casters=casters, jugando=pos >= vivos))

    exigir(muestras[0], "faltan muestras de sol de J1 dentro de la partida")
    tamano = muestras[0][0]["size"]
    resultado = []
    for i, filas in enumerate(muestras):
        exigir(filas and pases[i], f"J{i+1} sin trazas de sombras y postprocesado en el mapa")
        exigir(all(r["size"] == tamano for r in filas), f"J{i+1} usa otra resolución solar")
        exigir(any(r["near"] and r["far"] for r in filas), f"J{i+1} sin geometría en las dos cascadas solares")
        # En el exterior de Nuketown puede no haber focos visibles. En el
        # vestíbulo inicial de Kino se observan focos con geometría en cada visor.
        if mapa == "zombie_theater" or any(r["spots"] for r in filas):
            exigir(any(r["casters"] for r in filas), f"J{i+1} sin geometría de sombras de foco")
        rangos = {k: [min(r[k] for r in filas), max(r[k] for r in filas)]
                  for k in ("near", "far", "spots", "casters")}
        resultado.append(dict(jugador=i+1, rect=rutas[i], muestras=len(filas), pases=len(pases[i]),
                              muestras_juego=sum(r["jugando"] for r in filas),
                              pases_juego=sum(pos >= vivos for pos in pases[i]),
                              tiles=sorted({r["tile"] for r in filas if r["spots"]}), **rangos))
    return dict(prueba=raiz.name, mapa=mapa, tipo=tipo, sol=tamano, visores=resultado)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rutas", nargs="+", type=Path)
    parser.add_argument("--vistas", "--views", type=int, choices=range(1, 5), help="Cantidad esperada de cámaras locales")
    parser.add_argument("--solo-juego", action="store_true", help="Exigir datos tras la aparición de ambos en la selección MP breve")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    salida = []
    for ruta in args.rutas:
        try:
            salida.append(verificar(ruta, args.vistas, args.solo_juego))
        except (ValueError, OSError) as exc:
            print(f"ERROR en {ruta.name} — {exc}", file=sys.stderr)
            return 1
    if args.json:
        print(json.dumps(salida, indent=2))
    else:
        for prueba in salida:
            print(f"OK {prueba['prueba']}  {prueba['mapa']}  {prueba['tipo']}  sol {prueba['sol']} px")
            for v in prueba["visores"]:
                print(f"  J{v['jugador']} {v['rect']}  sombras/pases {v['muestras']}/{v['pases']}  "
                      f"en juego {v['muestras_juego']}/{v['pases_juego']}  near {v['near']} far {v['far']}  "
                      f"focos {v['spots']} tile {v['tiles']} casters {v['casters']}")
            if any(not v["muestras_juego"] or not v["pases_juego"] for v in prueba["visores"]):
                print("  La selección breve solo acredita el mapa. Usar MP prolongado para verificar ambos jugadores en acción.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
