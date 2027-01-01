# La ventana y el sonido en directo (paso 4)

Chipnotik entero, con su ventana, en AmigaOS 4 y MorphOS. Los módulos en Pacto son los de Chipnotik, sin tocar: aquí solo cambian
los puentes en C de `bibliotecas/`, que al construir ocupan el sitio de los suyos con las mismas funciones.

    SQLITE=carpeta/de/sqlite3 PACTO=ruta/pacto ./construir.sh amigaos4        (o morphos)

Deja en `build/SISTEMA/Chipnotik` el programa (unos 21 MB) y sus tipos de letra, y `./paquete.sh SISTEMA` hace con ello el `.lha`. SDL
no se usa: en MorphOS habría que instalarla aparte.

Lo que se abre es un programa pequeño, `lanzador.c`. El de verdad solo puede leer y escribir en la carpeta de la música, donde guarda la
colección. El lanzador lo abre en ella y se acuerda de cuál es, en `ENVARC:Chipnotik/carpeta`. Al elegir otra, el de verdad acaba
diciendo cuál, y el lanzador lo vuelve a abrir en esa. Si algo falla al arrancar, lo enseña en una ventana.

| Puente | Con qué |
|---|---|
| `sdl` | Ventana, teclado, ratón e iconos soltados: Intuition. Sonido: AHI, desde un proceso aparte con dos encargos de 43 ms |
| `sdl`, el diálogo | `asl.library`, desde otro proceso: la música no se para mientras se elige |
| `amiga` | El puerto ARexx ([AREXX.md](AREXX.md)) |
| `red` | La web, por https ([WEB.md](WEB.md)) |
| `letras` | FreeType, con los Noto Sans que van en `letras/`. Con `letras/otras.ttf`, también las letras que les falten (sin probar) |
| `sqlite` | SQLite, con el disco por dos.library. Un solo programa a la vez |
| `escena` | Los vídeos de demos se abren en el navegador |
| `mando` | Un hueco: las teclas multimedia no están |

## Resultado

En máquinas emuladas (QEMU, `pegasos2`), manejadas con `pruebas/vivo.py`. **No se ha probado en una máquina real.**

| Qué | AmigaOS 4.1 FE | MorphOS 3.22 |
|---|---|---|
| Lista, buscador, ondas, patrones, pausa, pantalla completa, cambiar de tamaño, salir y volver a abrir | bien | bien |
| Nombres de fichero con tildes y eñes | bien | bien |
| Colección estropeada (bytes al azar) | sale con un error | sale con un error |
| Elegir carpeta con el diálogo, y que se acuerde al volver a abrir | bien | bien |
| Abrir desde su icono, y abrirlo otra vez con una canción: la toca el que ya estaba | bien | bien |
| Soltar una canción en la ventana, y la rueda del ratón | bien | bien |
| Una carpeta donde no se puede escribir | lo dice, y ofrece la de siempre | lo dice, y ofrece la de siempre |
| 159 canciones estropeadas, una detrás de otra (`pruebas/arexx.c`) | ninguna lo tira | ninguna lo tira |
| Un tono de 480 Hz | sin cortes | sin cortes unas veces y otras no |
| Una canción, comparada con la de Linux (`pruebas/parecido.py`) | igual: de 0,975 a 1 en 11 segundos seguidos | **se corta** |

**Los cortes de MorphOS.** La máquina emulada recibe más de 80.000 interrupciones por segundo, también en reposo y sin Chipnotik, y sin
gráfica ni red puestas; AmigaOS 4, en la misma placa, casi ninguna. Al programa le queda tan poco procesador que no calcula la
canción a tiempo. Por eso aquí no se puede saber si en un MorphOS de verdad suena bien.

**La ventana cede el paso.** Pintar puede costar aquí más que tocar. Si solo suena una canción, pintar no se lleva más de la cuarta parte
del tiempo, y si la cola del sonido se ha vaciado hace poco, se pinta cuatro veces por segundo como mucho (`cada_cuanto`, en
`chipnotik.pacto`). No se ha podido medir cuánto mejora: en el MorphOS emulado la misma prueba da entre 40 y 300 ms callados por segundo,
según lo cargado que esté el ordenador.

## Trampas

- AHI admite dos encargos encadenados, uno sonando y otro esperando. Con más, la cadena se rompe. En MorphOS mezcla cada 20 ms: con
  encargos de 21 ms se cortaba.
- Intuition manda también los clics del borde de la ventana, y el programa los tomaba por suyos. Se tiran.
- La rueda llega en AmigaOS 4 como mensaje aparte (`IDCMP_EXTENDEDMOUSE`) y en MorphOS como teclas (0x7A y 0x7B).
- La red de QEMU se queda muda a ratos, y con ella el agente que maneja las pruebas. Chipnotik sigue tocando: `pruebas/vivo.py` hace dos
  fotos cuando pasa, para distinguirlo de un cuelgue.
- En MorphOS, un programa de C sin ningún destructor se queda colgado al salir (`corto/mos_fin.h`).
- La salida de errores de un programa lanzado va aparte: `SYS_Error` en AmigaOS 4 y `NP_Error` en MorphOS, sin que lo cierre él.
- En `r2` y `r13` no se toca: son del sistema. Nada de variables por hilo.

## Qué falta

- Probarlo en una máquina real: si va lo bastante rápido, y oírlo.
- Algunas canciones tardan en abrirse, porque antes se calcula cuánto duran. Mientras, la ventana no contesta. En el emulador, una
  estropeada llegó a un minuto.
- Parar el salvapantallas mientras suena.
- Los MIDI no suenan.
