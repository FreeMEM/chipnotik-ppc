#!/usr/bin/env python3
"""Los iconos de Workbench del paquete, para AmigaOS 4 y MorphOS.

    herramientas/iconos.py CARPETA

Escribe Chipnotik.info, el cajón, y dentro de Chipnotik/ los del programa y los textos. Cada uno lleva el dibujo de cuatro colores de
siempre y, detrás, el de color ("FORM ICON"), sacado de paquete/iconos/*.svg con rsvg-convert e ImageMagick."""
import struct
import subprocess
import sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
CAJON, PROGRAMA, DOCUMENTO = 2, 3, 4
SIN_SITIO = 0x80000000
LADO = 64


def dibuja(svg):
    """El dibujo en LADO x LADO: un número de color por punto (el 0, transparente) y los colores"""
    png = subprocess.run(["rsvg-convert", "-w", str(LADO), "-h", str(LADO), svg], check=True, capture_output=True).stdout
    b = subprocess.run(["magick", "png:-", "-depth", "8", "rgba:-"], input=png, check=True, capture_output=True).stdout
    puntos = [b[i:i + 4] for i in range(0, len(b), 4)]
    # Sin medias tintas en la transparencia: un icono así no sabe qué hay detrás. Los colores, a 32 niveles, caben de sobra.
    colores, va = {None: 0}, []
    for r, g, a, t in puntos:
        c = None if t < 128 else (r & 0xF8 | r >> 5, g & 0xF8 | g >> 5, a & 0xF8 | a >> 5)
        va.append(colores.setdefault(c, len(colores)))
    assert len(colores) <= 256, f"{svg}: {len(colores)} colores"
    return va, [c or (0x95, 0x95, 0x95) for c in colores]


def trozo(nombre, d):
    return nombre + struct.pack(">I", len(d)) + d + b"\0" * (len(d) & 1)


def de_color(va, colores):
    paleta = bytes(x for c in colores for x in c)
    cara = struct.pack(">BBBBH", LADO - 1, LADO - 1, 0, 0x11, len(paleta) - 1)
    imagen = struct.pack(">BBBBBBHH", 0, len(colores) - 1, 3, 0, 0, 8, len(va) - 1, len(paleta) - 1) + bytes(va) + paleta
    d = b"ICON" + trozo(b"FACE", cara) + trozo(b"IMAG", imagen)
    return b"FORM" + struct.pack(">I", len(d)) + d


def de_cuatro(va, colores):
    """Los dos planos de bits: 1 negro, 2 blanco, 3 azul (el color, según lo claro que sea)"""
    r = b""
    claro = [0 if i == 0 else 1 if sum(c) < 200 else 3 if sum(c) < 480 else 2 for i, c in enumerate(colores)]
    for plano in (0, 1):
        for y in range(LADO):
            bits = 0
            for x in range(LADO):
                bits = bits << 1 | claro[va[y * LADO + x]] >> plano & 1
            r += bits.to_bytes(LADO // 8, "big")
    return r


def texto(s):
    b = s.encode("latin-1") + b"\0"
    return struct.pack(">I", len(b)) + b


def info(svg, tipo, con=None, datos=(), pila=0):
    va, colores = dibuja(svg)
    r = struct.pack(">HH", 0xE310, 1) + struct.pack(">IhhhhHHHIIIIIHI", 0, 0, 0, LADO, LADO, 4, 3, 1, 1, 0, 0, 0, 0, 0, 1)
    r += struct.pack(">BBIIIIIII", tipo, 0, bool(con), bool(datos), SIN_SITIO, SIN_SITIO, tipo == CAJON, 0, pila)
    if tipo == CAJON:
        r += struct.pack(">hhhhbbIIIIIIIhhHHH", 80, 60, 420, 220, -1, -1, 0, 0, 0, 0, 0, 0, 0, 90, 40, 0xFFFF, 0xFFFF, 1) + struct.pack(">ii", 0, 0)
    r += struct.pack(">hhhhhIBBI", 0, 0, LADO, LADO, 2, 1, 3, 0, 0) + de_cuatro(va, colores)
    if con:
        r += texto(con)
    if datos:
        r += struct.pack(">I", (len(datos) + 1) * 4) + b"".join(texto(t) for t in datos)
    if tipo == CAJON:
        r += struct.pack(">IH", 0, 0)
    return r + de_color(va, colores)


def main():
    a = Path(sys.argv[1])
    svg = R / "paquete/iconos"
    (a / "Chipnotik.info").write_bytes(info(svg / "cajon.svg", CAJON))
    (a / "Chipnotik/Chipnotik.info").write_bytes(info(svg / "chipnotik.svg", PROGRAMA, pila=65536))
    for n in ("LEEME", "README"):
        (a / f"Chipnotik/{n}.info").write_bytes(info(svg / "texto.svg", DOCUMENTO, con="SYS:Utilities/MultiView"))


if __name__ == "__main__":
    main()
