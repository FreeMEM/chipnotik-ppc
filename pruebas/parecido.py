#!/usr/bin/env python3
"""¿Lo grabado de una máquina emulada es la canción? parecido.py grabado.wav de_aquí.wav

Lo segundo es el WAV de a_wav nativo. No puede ser igual muestra a muestra: AHI mezcla a su frecuencia y a su volumen. Se
busca dónde empieza y se da el parecido de cada segundo, de 0 a 1."""
import sys

import numpy as np

a, b = (np.frombuffer(open(f, "rb").read()[44:], "<i2").astype(float) for f in sys.argv[1:3])
a, b = (x[: len(x) // 2 * 2].reshape(-1, 2).sum(axis=1) for x in (a, b))
n = 48000
def segundos(d):
    """El parecido de cada segundo si lo grabado va d muestras por detrás de la canción."""
    r = []
    for k in range(int(len(a) / n)):
        x = a[k * n : k * n + n]
        i = k * n + d
        if i < 0 or i + n > len(b) or np.abs(x).max() < 50:
            continue
        r.append(abs(np.corrcoef(x, b[i : i + n])[0, 1]) if b[i : i + n].std() else 0.0)
    return r


# Una canción se repite: se prueban los sitios donde encaja cada segundo y se elige el que mejor va a todos.
sitios = set()
for k in range(int(len(a) / n)):
    x = a[k * n : k * n + n]
    if np.abs(x).max() >= 50:
        c = np.fft.irfft(np.fft.rfft(b, len(b) + n) * np.conj(np.fft.rfft(x, len(b) + n)))[: len(b)]
        sitios.add(int(np.argmax(np.abs(c))) - k * n)
d = max(sitios, key=lambda d: sum(segundos(d)))
print(f"desfase {d / n:+.3f} s; parecido de cada segundo: {' '.join(f'{r:.3f}' for r in segundos(d))}")
