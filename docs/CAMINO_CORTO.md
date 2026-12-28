# El camino corto (paso 1)

Pacto → WebAssembly → C (`wasm2c`) → el gcc de AmigaOS 4 y el de MorphOS. Es un paso intermedio y automático, para saber si el
sonido sale igual en un procesador big-endian antes de que Pacto genere PowerPC por sí mismo.

## Qué hay

- `corto/construir.sh fuentes`: el WebAssembly y su C, desde el código de Chipnotik. Luego, `aos4`, `mos`, `linuxppc` o `anfitrion`.
  El programa es `a_wav`: pasa una canción a WAV. Pide por la consola el fichero, los segundos y el nombre del WAV.
- `corto/wasi.c`: la consola y los ficheros, con la biblioteca de C. `corto/memoria.c`: la memoria del programa.
- `corto/sinte.pacto`: en el sitio de FluidSynth. Los MIDI no suenan.
- `pruebas/compara.py`: compara con el `a_wav` nativo de Linux, muestra a muestra. `pruebas/maquina.py`: lo mismo dentro de un
  AmigaOS 4 o un MorphOS emulado (el disco de cada sistema lo pone quien lo tenga).

Hacen falta el compilador de Pacto, [wabt](https://github.com/WebAssembly/wabt) 1.0.42 en `build/herramientas/`, podman con las
imágenes de `AGENTS.md` y, para `linuxppc`, un gcc de PowerPC para Linux y `qemu-ppc`.

## Resultado

Lo mismo muestra a muestra que el Chipnotik nativo de Linux (x86-64), y con el mismo título, autor y formato:

| Dónde | Canciones | Iguales |
|---|---|---|
| El C, en Linux x86-64 | 911 (una por carpeta de la colección), 5 s | 911 |
| El C, en PowerPC big-endian (`qemu-ppc`) | las mismas, 1 s (5 s las 24 que empiezan en silencio) | 911 |
| AmigaOS 4.1 FE en QEMU (`pegasos2`, 7447) | 72 de todas las máquinas, 3 s | 72 |
| MorphOS 3.22 en QEMU (`pegasos2`) | las mismas, 3 s | 72 |

Con ficheros estropeados (bytes cambiados o cortados) hace lo mismo que el nativo, también al fallar: 304 en x86-64, 228 en
PowerPC, 72 en AmigaOS 4 y 10 en MorphOS. Hay ficheros estropeados que hacen trabajar muchísimo a la máquina imitada: uno tarda 1 segundo en
Linux, 40 en `qemu-ppc` y casi 6 minutos en el MorphOS emulado. Al tocar en directo hará falta un tope de tiempo.

**Ninguna prueba es en una máquina real.** Todo es QEMU. No se ha oído por unos altavoces de Amiga: solo se ha comparado el WAV.
Tampoco se ha medido la velocidad: la del emulador no dice nada de la de un G4 o un X5000.

## Lo que costó

- **`-ffp-contract=off`**: sin él, gcc junta la multiplicación y la suma en una instrucción de PowerPC que redondea una sola vez, y
  los decimales pueden no salir igual.
- **La memoria en big-endian va del revés** (el byte 0 al final): así `wasm2c` lee los números de una vez. Lo que se comparte con el
  sistema se copia byte a byte.
- **newlib de AmigaOS 4** no aprovecha enseguida los bloques grandes que se sueltan. `wasm2c` pide uno nuevo cada 64 KB: con
  16 MB en uso ya no quedaba memoria. `corto/memoria.c` crece pocas veces y con un tope.
- **MorphOS, al salir**: con la biblioteca de C de su gcc (`-noixemul`), un programa sin ningún destructor cuelga la máquina.
  `corto/mos_fin.h` pone uno vacío.
- **MorphOS, 32 MB**: un salto de PowerPC no llega más lejos, y el programa lleva 52 MB de código. Hoy enlaza porque el único salto que
  no llegaba era a una función que no se usa. Es frágil: puede dejar de enlazar al crecer Chipnotik.
- **El tamaño**: 57 MB de programa, por 20 en Linux. Más de la mitad son tres funciones de `cancion.pacto` que LLVM hace
  gigantes (abrir una canción y rellenar el sonido). gcc tarda en cada una entre tres y seis minutos y gasta más de 2 GB, y sin
  optimizar ni siquiera caben. No sirve como programa para repartir.
- **Las letras**: los títulos salen en UTF-8, y la consola de AmigaOS 4 espera Latin-1. Las tildes se ven mal. Sin arreglar.
- **La llave de disco de Pacto** se respeta: solo se abre lo de la carpeta desde la que se lanza. En un Amiga, `SYS:` y una `/` al
  principio saldrían de ella, y se rechazan. Probado en los dos.
