#!/usr/bin/env python3
"""Compara, muestra a muestra, el sonido de un a_wav hecho por el camino corto con el del a_wav nativo de Linux.

    pruebas/compara.py elige MÚSICA lista.txt           una canción por formato (carpeta) de esa colección: la primera que
                                                        el nativo conoce y suena
    pruebas/compara.py toca lista.txt MÚSICA EJECUTABLE [--con qemu-ppc] [--segundos 5] [--trozo 1/4]
                                                        toca cada una con los dos y dice si salen iguales. Con
                                                        --estropea N, una copia con bytes cambiados o cortada (N es la
                                                        semilla): los dos tienen que hacer lo mismo, también fallar

Cada programa corre en una caja (bwrap) que solo ve la colección, en solo lectura, y una carpeta para su WAV."""
import argparse
import array
import concurrent.futures as cf
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

R = Path(__file__).resolve().parent.parent
NATIVO = R / "build/a_wav-nativo"


def toca(exe, musica, cancion, segundos, con=(), tiempo=300, cual=0):
    """(bytes del WAV o None, lo que dice, lo que tarda)"""
    with tempfile.TemporaryDirectory(dir=R / "build") as d:
        orden = ["bwrap", "--ro-bind", "/", "/", "--tmpfs", "/mnt", "--ro-bind", str(musica), "/mnt/m", "--bind", d, "/mnt/s",
                 "--chdir", "/mnt", *con, str(exe)]
        t = time.time()
        try:
            r = subprocess.run(orden, input=f"m/{cancion}\n{segundos}\ns/x.wav\n\n{cual}\n".encode(), capture_output=True, timeout=tiempo)
            dice = (r.stdout + r.stderr).decode("utf-8", "replace").strip()
        except subprocess.TimeoutExpired:
            return None, f"no acaba en {tiempo} s", time.time() - t
        f = Path(d) / "x.wav"
        return (f.read_bytes() if f.exists() and r.returncode == 0 else None), dice, time.time() - t


def muestras(wav):
    m = array.array("h", wav[44:])
    if sys.byteorder == "big":
        m.byteswap()
    return m


def estropea(f, d, semilla):
    """Copia la carpeta de una canción a d (sin subcarpetas) con esa canción estropeada; su nombre"""
    for x in f.parent.iterdir():
        if x.is_file() and x.stat().st_size < 3_000_000 and (x == f or len(os.listdir(d)) < 200):
            shutil.copy(x, d / x.name)
    r, b = random.Random(f"{semilla} {f.name}"), bytearray(f.read_bytes())
    for _ in range(r.choice((1, 4, 30))):
        b[r.randrange(len(b)) if r.random() < 0.5 else r.randrange(min(len(b), 1200))] = r.choice((0, 0x7F, 0x80, 0xFF, r.randrange(256)))
    if r.random() < 0.3:
        del b[r.randrange(len(b)):]
    (d / f.name).write_bytes(b)
    return f.name


def elige(musica, lista):
    carpetas = {}
    for f in sorted(musica.rglob("*")):
        p = f.relative_to(musica).parts
        if len(p) > 2 and f.is_file() and f.stat().st_size < 3_000_000:
            carpetas.setdefault(p[:2], []).append(f)

    def una(fs):
        for f in fs[:: max(1, len(fs) // 6)][:6]:
            w, _, _ = toca(NATIVO, musica, f.relative_to(musica), 5, tiempo=20)
            if w and any(muestras(w)):
                return str(f.relative_to(musica))
        return None
    with cf.ThreadPoolExecutor(8) as e:
        sale = [x for x in e.map(una, carpetas.values()) if x]
    lista.write_text("\n".join(sale) + "\n")
    print(f"{len(sale)} canciones de {len(carpetas)} carpetas")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("que", choices=["elige", "toca"])
    ap.add_argument("a", type=Path)
    ap.add_argument("b", type=Path)
    ap.add_argument("exe", nargs="?", type=Path)
    ap.add_argument("--con", default="")
    ap.add_argument("--segundos", type=int, default=5)
    ap.add_argument("--trozo", default="1/1")
    ap.add_argument("--estropea", type=int)
    ap.add_argument("--tiempo", type=int, default=300)
    ap.add_argument("--hilos", type=int, default=8)
    a = ap.parse_args()
    if a.que == "elige":
        return elige(a.a.resolve(), a.b)
    k, n = map(int, a.trozo.split("/"))
    canciones = [x for x in a.a.read_text().splitlines() if x][k - 1::n]
    musica, exe, con = a.b.resolve(), a.exe.resolve(), a.con.split()
    if faltan := [c for c in canciones if not (musica / c).is_file()]:
        sys.exit(f"no están en {musica}: {len(faltan)} de {len(canciones)}, como {faltan[0]}")

    def par(c):
        if a.estropea is None:
            return c, toca(NATIVO, musica, c, a.segundos), toca(exe, musica, c, a.segundos, con, a.tiempo)
        with tempfile.TemporaryDirectory(dir=R / "build") as d:
            n = estropea(musica / c, Path(d), a.estropea)
            return c, toca(NATIVO, d, n, a.segundos, (), 20), toca(exe, d, n, a.segundos, con, a.tiempo)
    iguales, malas, fallan, lento = 0, 0, 0, []
    with cf.ThreadPoolExecutor(a.hilos) as e:
        for c, (w0, d0, _), (w1, d1, t1) in e.map(par, canciones):
            lento.append((t1, c))
            # Fallar los dos igual solo está bien con ficheros estropeados: las de la lista suenan aquí.
            if w0 == w1 and d0 == d1 and (w0 is not None or a.estropea is not None):
                iguales += 1
                fallan += w0 is None
                continue
            malas += 1
            if w0 is None or w1 is None or len(w0) != len(w1):
                print(f"DISTINTO  {c}\n    aquí: {d0[-200:]}\n    allí: {d1[-200:]}")
                continue
            m0, m1 = muestras(w0), muestras(w1)
            dif = [abs(x - y) for x, y in zip(m0, m1)]
            print(f"DISTINTO  {c}: {sum(x > 0 for x in dif)} muestras de {len(dif)}, la que más {max(dif)}, la primera la "
                  f"{next((i for i, x in enumerate(dif) if x), -1)}" + ("" if d0 == d1 else f"\n    aquí: {d0}\n    allí: {d1}"))
    lento.sort(reverse=True)
    print(f"{iguales} iguales ({fallan} fallan aquí y allí), {malas} distintas, de {a.segundos} s cada una. La más lenta: {lento[0][0]:.1f} s, {lento[0][1]}")
    return 1 if malas else 0


if __name__ == "__main__":
    os.makedirs(R / "build", exist_ok=True)
    sys.exit(main())
