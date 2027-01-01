#!/usr/bin/env python3
"""Maneja un programa con ventana dentro de un AmigaOS 4 o un MorphOS emulado: fotos, teclas, ratón y sonido grabado.

    pruebas/vivo.py aos4|mos fichero,fichero... paso paso...

Los ficheros van en un CD, "CORTO:". Los pasos, en orden:
    orden:TEXTO        lanza esa orden y espera; enseña lo que diga. Con larga:TEXTO, espera hasta un minuto en vez de 12 segundos, o los
                       que diga la variable LARGA
    lanza:TEXTO        la lanza y sigue. Lo que diga queda en RAM:dice
    lee:RUTA           enseña un fichero de allí
    pon:FICHERO=RUTA   deja allí uno de aquí, y trae:RUTA=FICHERO, al revés
    foto:X.png  espera:SEGUNDOS  teclas:a,ret,ctrl-f...  graba:X.wav  para
    raton:DX,DY        mueve el ratón eso, desde donde esté, poco a poco para que el sistema no lo acelere
    boton:N (1 izquierdo, 2 central, 4 derecho, 0 suelta)
    rueda:N

La máquina se arranca con las mismas variables que pruebas/maquina.py."""
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import maquina


def monitor(tmp, orden, espera=0.5):
    with socket.socket(socket.AF_UNIX) as c:
        c.connect(str(tmp / "monitor"))
        c.settimeout(espera)
        c.sendall((orden + "\n").encode())
        d = b""
        try:
            while d.count(b"(qemu)") < 2:
                x = c.recv(65536)
                if not x:
                    break
                d += x
        except socket.timeout:
            pass
    return d.decode("latin-1")


def main():
    sistema, ficheros, pasos = sys.argv[1], sys.argv[2].split(","), sys.argv[3:]
    t0, lanzadas = time.time(), 0
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))  # (si no, la máquina se quedaría en marcha)
    # (la ruta de un socket no puede ser larga)
    with tempfile.TemporaryDirectory(prefix="vivo") as tmp:
        tmp = Path(tmp)
        (tmp / "cd").mkdir()
        for f in ficheros:
            (shutil.copytree if Path(f).is_dir() else shutil.copy)(f, tmp / "cd" / Path(f).name)
        subprocess.run(["xorriso", "-as", "mkisofs", "-quiet", "-R", "-J", "-V", "CORTO", "-o", tmp / "cd.iso", tmp / "cd"], check=True, capture_output=True)
        m = maquina.Maquina(sistema, tmp, tmp / "cd.iso", vivo=True)
        try:
            try:
                m.conecta(60)
            except OSError:
                monitor(tmp, f"screendump {tmp}/foto.ppm", 3)
                subprocess.run(["magick", tmp / "foto.ppm", f"build/no-contesta-{m.puerto}.png"], check=True)
                sys.exit(f"[{time.time() - t0:.0f} s] el agente no contesta: build/no-contesta-{m.puerto}.png")
            for _ in range(60):
                if m.run("C:List CORTO: QUICK")[0] == 0:
                    break
                time.sleep(1)
            if sistema == "aos4":
                # La tarjeta de esta máquina, por si el disco tiene elegida otra: el modo "VIA-AC97:HiFi 16 bit stereo++", para
                # todas las unidades de AHI. Solo en la copia del disco que se tira al acabar.
                d = m.get("ENV:Sys/ahi.prefs") or b""
                i = d.find(b"AHIU")
                while i >= 0:
                    d = d[:i + 12] + b"\x02\0\0\x02" + d[i + 16:]
                    i = d.find(b"AHIU", i + 4)
                m.put("ENV:Sys/ahi.prefs", d)
            print(f"[{time.time() - t0:.0f} s] arrancado", flush=True)
            for p in pasos:
                que, _, x = p.partition(":")
                if que in ("orden", "larga"):
                    r = m.run(x, int(os.environ.get("LARGA", 60)) if que == "larga" else 12)
                    print(f"{x} -> {r[0]}\n{r[1][-3000:]}")
                elif que == "lanza":
                    # (cada una en su fichero: el de una que sigue en marcha está ocupado)
                    lanzadas += 1
                    m.put(f"RAM:lanza{lanzadas}", f"Stack 200000\nCD CORTO:\n{x}\n".encode("latin-1"))
                    print("lanza ->", m.run(f"Run >NIL: <NIL: Execute RAM:lanza{lanzadas}", 5)[0])
                elif que == "lee":
                    d = m.get(x)
                    print(f"--- {x}\n" + ("(no está)" if d is None else d.decode("utf-8", "replace")))
                elif que == "pon":
                    de, _, a = x.partition("=")
                    print("pon ->", m.put(a, Path(de).read_bytes()))
                elif que == "trae":
                    de, _, a = x.rpartition("=")
                    d = m.get(de)
                    print("trae ->", None if d is None else len(d))
                    Path(a).write_bytes(d or b"")
                elif que == "foto":
                    monitor(tmp, f"screendump {tmp}/foto.ppm", 3)
                    time.sleep(0.5)
                    subprocess.run(["magick", tmp / "foto.ppm", x], check=True)
                elif que == "espera":
                    time.sleep(float(x))
                elif que == "teclas":
                    for k in x.split(","):
                        monitor(tmp, f"sendkey {k}", 0.2)
                        time.sleep(0.2)
                elif que == "raton":
                    dx, dy = map(int, x.split(","))
                    n = max(abs(dx), abs(dy), 1)
                    with socket.socket(socket.AF_UNIX) as c:
                        c.connect(str(tmp / "monitor"))
                        for i in range(n):
                            c.sendall(b"mouse_move %d %d\n" % (dx * (i + 1) // n - dx * i // n, dy * (i + 1) // n - dy * i // n))
                            time.sleep(0.004)
                        time.sleep(0.3)
                elif que == "rueda":
                    monitor(tmp, f"mouse_move 0 0 {x}", 0.2)
                elif que == "boton":
                    monitor(tmp, f"mouse_button {x}", 0.2)
                elif que == "graba":
                    grabado = Path(x).resolve()
                    monitor(tmp, f"wavcapture {tmp}/son.wav son 48000 16 2")
                elif que == "para":
                    monitor(tmp, "stopcapture 0")
                    shutil.copy(tmp / "son.wav", grabado)
                else:
                    sys.exit(f"no conozco el paso {p}")
                print(f"[{time.time() - t0:.0f} s] {p[:60]}", flush=True)
        except TimeoutError:
            # ¿Se ha parado la máquina, o solo la red del emulador? Dos fotos separadas lo dicen: si suena algo, se mueve.
            for i in (1, 2):
                monitor(tmp, f"screendump {tmp}/foto.ppm", 3)
                subprocess.run(["magick", tmp / "foto.ppm", f"build/callada{i}-{sistema}.png"], check=True)
                time.sleep(3)
            sys.exit(f"[{time.time() - t0:.0f} s] el agente ha dejado de contestar: build/callada1-{sistema}.png y callada2")
        finally:
            m.p.terminate()
            m.p.wait()


if __name__ == "__main__":
    main()
