# Plan

Meta: Chipnotik entero en AmigaOS 4.1 y MorphOS, y que Tachyon le pase las canciones que se pulsen en una web.

1. **Que suene algo, por el camino corto.** Chipnotik ya se compila a WebAssembly. Pasar ese WebAssembly a C con `wasm2c` (wabt) y compilarlo con el gcc cruzado de cada sistema. Primer programa: de una canción a un WAV, sin ventana. Es una idea sin probar: si no sale, se apunta por qué y se va al paso 2.
2. **Que Pacto genere PowerPC.** Pacto usa LLVM, que ya sabe hacer código `ppc32`. Falta el destino en `compilador/llvm` y, sobre todo, su biblioteca de apoyo (`compilador/rt`, en Rust), porque Rust no conoce ni AmigaOS 4 ni MorphOS. Estudiarlo y proponerlo antes de empezar.
3. **Medir.** Cuánta CPU pide cada máquina imitada. Decide si basta el paso 1 o hace falta el 2, y qué consolas se dejan fuera.
4. **Sonido en directo** por AHI, y ventana. SDL existe en los dos sistemas: ver si sirve la de Chipnotik antes de hacer otra.
5. **Que se deje mandar.** Un puerto ARexx (abrir, parar, seguir, siguiente, qué suena), con las mismas órdenes que el de 68k. Es lo que usará Tachyon.
