#!/usr/bin/env python3
"""Mira lo que ha grabado pruebas/vivo.py: cuánto suena, cuántos cortes hay y a qué tono: oye.py fichero.wav"""
import sys

import numpy as np

d = np.frombuffer(open(sys.argv[1], "rb").read()[44:], "<i2")
d = d[: len(d) // 2 * 2].reshape(-1, 2)
suena = np.abs(d).max(axis=1) > 8
print(f"{len(d) / 48000:.2f} s grabados")
if suena.any():
    i, j = suena.argmax(), len(suena) - suena[::-1].argmax()
    # Los cortes: más de 2 ms seguidos en silencio entre el principio y el final.
    borde = np.flatnonzero(np.diff(np.concatenate(([0], (~suena[i:j]).astype(int), [0]))))
    cortes = [(a, b) for a, b in zip(borde[::2], borde[1::2]) if b - a > 96]
    print(f"suena desde {i / 48000:.2f} s hasta {j / 48000:.2f} s; cortes: {len(cortes)}, {sum(b - a for a, b in cortes) / 48:.0f} ms en total", [f"{(i + a) / 48000:.2f}+{(b - a) / 48:.0f}ms" for a, b in cortes[:12]])
    x = d[i:j, 0].astype(float)
    f = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    print(f"tono más fuerte: {f.argmax() * 48000 / len(x):.1f} Hz; máximo izquierda {np.abs(d[:, 0]).max()}, derecha {np.abs(d[:, 1]).max()}")
