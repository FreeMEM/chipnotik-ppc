# La ventana y el sonido en directo (paso 4)

Chipnotik entero, con su ventana, en AmigaOS 4 y MorphOS. Los módulos en Pacto son los de Chipnotik, sin tocar: aquí solo cambian
los puentes en C de `bibliotecas/`, que al construir ocupan el sitio de los suyos con las mismas funciones.

    SQLITE=carpeta/de/sqlite3 PACTO=ruta/pacto ./construir.sh amigaos4        (o morphos)

Deja en `build/SISTEMA/Chipnotik` el programa (unos 21 MB) y sus tipos de letra. Se abre desde la carpeta de la música, que tiene
que poder escribirse: allí guarda la colección. SDL no se usa: en MorphOS habría que instalarla aparte.

| Puente | Con qué |
|---|---|
| `sdl` | Ventana, teclado, ratón e iconos soltados: Intuition. Sonido: AHI, desde un proceso aparte con dos encargos de 43 ms |
| `letras` | FreeType, con los Noto Sans que van en `letras/`. Con `letras/otras.ttf`, también las letras que les falten (sin probar) |
| `sqlite` | SQLite, con el disco por dos.library. Un solo programa a la vez |
| `mando`, `escena`, `red` | Huecos: las teclas multimedia, el vídeo y la web no están |

## Resultado

En máquinas emuladas (QEMU, `pegasos2`), manejadas con `pruebas/vivo.py`. **No se ha probado en una máquina real.**

| Qué | AmigaOS 4.1 FE | MorphOS 3.22 |
|---|---|---|
| Lista, buscador, ondas, patrones, pausa, pantalla completa, cambiar de tamaño, salir y volver a abrir | bien | bien |
| Nombres de fichero con tildes y eñes | bien | bien |
| Colección estropeada (bytes al azar) | sale con un error | sale con un error |
| Un tono de 480 Hz | sin cortes | sin cortes unas veces y otras no |
| Una canción, comparada con la de Linux (`pruebas/parecido.py`) | igual: de 0,975 a 1 en 11 segundos seguidos | **se corta** |

**Los cortes de MorphOS.** La máquina emulada recibe más de 80.000 interrupciones por segundo, también en reposo y sin Chipnotik, y sin
gráfica ni red puestas; AmigaOS 4, en la misma placa, casi ninguna. Al programa le queda tan poco procesador que no calcula la
canción a tiempo. Por eso aquí no se puede saber si en un MorphOS de verdad suena bien.

## Trampas

- AHI admite dos encargos encadenados, uno sonando y otro esperando. Con más, la cadena se rompe. En MorphOS mezcla cada 20 ms: con
  encargos de 21 ms se cortaba.
- Intuition manda también los clics del borde de la ventana, y el programa los tomaba por suyos. Se tiran.
- La rueda llega en AmigaOS 4 como mensaje aparte (`IDCMP_EXTENDEDMOUSE`) y en MorphOS como teclas (0x7A y 0x7B).
- En `r2` y `r13` no se toca: son del sistema. Nada de variables por hilo.

## Qué falta

- Probarlo en una máquina real: si va lo bastante rápido, y oírlo.
- El diálogo de "Elegir carpeta": el botón dice que se arrastre la carpeta. Arrastrar iconos y la rueda están escritos y sin probar.
- Parar el salvapantallas mientras suena.
- Los errores al arrancar solo salen en la consola: abierto con un icono no se ven.
- Los MIDI no suenan. La web y ARexx son los pasos 5 y 6.
