# Pacto genera PowerPC (paso 2)

Chipnotik compilado por Pacto directamente para AmigaOS 4 y MorphOS, sin C ni WebAssembly de por medio. Es una primera versión:
el destino ya está en Pacto. Cómo está hecho y lo que le falta, en su `docs/destino-powerpc.md`.

    pacto build a_wav.pacto --target amigaos4     (o morphos; powerpc es Linux, para probar con qemu-ppc)

`a_wav.pacto` es el mismo programa del [camino corto](CAMINO_CORTO.md), con `corto/sinte.pacto` en el sitio de FluidSynth. Se compara
con los mismos guiones: `pruebas/compara.py` y `pruebas/maquina.py --exe`.

## Resultado

Lo mismo muestra a muestra que el Chipnotik nativo de Linux, y con el mismo título, autor y formato:

| Dónde | Canciones | Iguales |
|---|---|---|
| PowerPC de Linux (`qemu-ppc`) | 911 (una por carpeta de la colección), 1 s | 911 |
| AmigaOS 4.1 FE en QEMU | 72 de todas las máquinas, 3 s | 72 |
| MorphOS 3.22 en QEMU | las mismas, 3 s | 72 |

Con 72 ficheros estropeados hace lo mismo que el nativo, también al fallar (solo en `qemu-ppc`). En los dos sistemas, un programa de
prueba no pudo leer ni escribir fuera de su carpeta (`SYS:`, `RAM:`, `/`, `..`, `*`). Un enlace del disco que lleve fuera no está cubierto.

El programa ocupa 17 MB; por el camino corto eran 57. En el MorphOS emulado, tres segundos de una canción tardan 5 segundos, carga incluida;
antes eran 11. **Ninguna prueba es en una máquina real**, y lo que tarda el emulador no dice lo que tardará un Amiga.

## Lo que costó

- **La pila.** Pacto necesita bastante, y ninguno de los dos sistemas avisa si no hay: AmigaOS 4 se caía y MorphOS se atascaba. Ahora el programa pide 16 MB.
- **Las variables por hilo** usan un registro que en los dos sistemas es del sistema. MorphOS no cargaba el programa. Ya no las hay.
- **MorphOS carga cada parte del programa por su lado**: el código que busca los datos por su distancia lee donde no es. Va con `-fno-pic`.
- **Compilar tarda** entre cuatro y seis minutos: casi todo es una función enorme, la que abre una canción.

`qemu-ppc` no ve ninguno de los tres primeros: hay que probar siempre dentro de los dos sistemas.

## Lo nuevo de la 0.3.1

Saturn, Dreamcast, DefleMask y Silmarils, en `qemu-ppc`, 3 segundos de cada canción: de 178, 174 suenan igual que en Linux y las otras cuatro
no se abren en ninguno de los dos. Con las mismas estropeadas hace lo mismo que en Linux; en una, el mensaje de error sale cortado, porque
lleva un byte 0. En los dos sistemas emulados se han abierto 34 buenas y 20 estropeadas, sin que el programa se cierre.
