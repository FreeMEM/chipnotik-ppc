#!/usr/bin/env python3
"""¿Lo grabado de una máquina emulada es la canción? parecido.py grabado.wav de_aquí.wav

Lo segundo es el WAV de a_wav nativo. No puede ser igual muestra a muestra: AHI mezcla a su frecuencia y a su volumen. Se
busca dónde empieza y se da el parecido de cada segundo, de 0 a 1."""
import sys

import numpy as np

a, b = (np.frombuffer(open(f, "rb").read()[44:], "<i2").astype(float) for f in sys.argv[1:3])
a, b = (x[: len(x) // 2 * 2].reshape(-1, 2).sum(axis=1) for x in (a, b))
n = 48000
s = []
for k in range(int(len(a) / n) - 1):
    x = a[k * n : k * n + n]
    if np.abs(x).max() < 50:
        continue
    # Dónde cae este segundo en la canción, y cuánto se parece ahí.
    c = np.fft.irfft(np.fft.rfft(b, len(b) + n) * np.conj(np.fft.rfft(x, len(b) + n)))[: len(b)]
    i = int(np.argmax(np.abs(c)))
    y = b[i : i + n]
    s.append((k, i / n - k, abs(np.corrcoef(x[: len(y)], y)[0, 1])))
print("segundo, desfase y parecido:", " ".join(f"{k}:{d:+.3f}:{r:.3f}" for k, d, r in s))
