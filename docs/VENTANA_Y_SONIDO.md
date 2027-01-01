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

**El sonido, antes que nada.** Mientras suena una canción, el programa pinta la ventana, mide lo fuerte que suena y busca cuánto dura, y
cada cosa puede costar aquí tanto como tocar. Por eso, en `chipnotik.pacto`:

- Lo de medir y buscar se aparta si la cola del sonido va corta, y sigue cuando hay de sobra (`alimenta`).
- Pintar no se lleva más de la cuarta parte del tiempo, y cada vez que el sonido se queda corto, la mitad que antes, hasta que suena otra
  canción (`cada_cuanto`).

**Cuánto cuesta tocar cada formato.** En millones de instrucciones de PowerPC por cada segundo de música, con una canción de cada uno
(`pruebas/gasta.sh`, 01/01/2027, sin contar la ventana):

| Formato | Millones | | Formato | Millones |
|---|---|---|---|---|
| MOD, S3M, IT, XM | 26 a 36 | | PlayStation (`.minipsf`) | 350 a 380 |
| YM | 37 | | QSound (`.miniqsf`) | 381 |
| SAP | 52 | | NES con VRC7 | 405 |
| KSS | 68 | | X68000 (`.mdx`) | 260 a 430 |
| Game Boy, Nintendo DS | 83 | | Un `.vgm` con síntesis FM | 520 |
| PC Engine, Atari ST (`.sndh`) | 100 | | PlayStation 2 | 607 |
| WonderSwan | 144 | | **SID** (desde 32d69b9, 160) | **780 a 845** |
| AY | 169 | | Nintendo 64 | 880 |
| Super Nintendo | 290 a 370 | | Saturn | 1120 |
| Game Boy Advance | 327 | | Dreamcast | 1330 |

Una Sam460 va a unos 1150 millones de ciclos por segundo. Si hiciera una instrucción en cada uno, Dreamcast no le cabría, y un SID se
llevaría tres cuartas partes. Es una cuenta, no una medida hecha allí. Mientras Chipnotik mide el volumen y busca la duración, además, toca la
canción otra vez.

**Los SID se cortaban en los dos emuladores porque costaban mucho**, no por las cuentas con decimales, como decía antes este documento: solo
son el 7 %. Cuatro de cada diez instrucciones se iban en mirar en cada ciclo si tocaba mover el volumen de cada voz. Desde el 32d69b9 de
Chipnotik eso se calcula de antemano, y `1942.sid` pasa de 843 millones a 160. En AmigaOS 4 emulado callaba unos 500 ms de cada segundo, y
ahora casi nada: 285 ms en el peor segundo de dieciocho. Un módulo, un AY, un YM o un SAP suenan sin cortes.

**Cuánto cuesta la ventana.** Con un `.s3m`, en la 0.4.1, más que la música. En AmigaOS 4 emulado, en 5 segundos (01/01/2027):

| | Tocar | Pintar | Mandarlo a la pantalla | Cuadros | Sin hacer nada |
|---|---|---|---|---|---|
| 0.4.1 | 1,0 a 1,3 s | 1,8 s | 0,4 s | 83 | 1,6 a 1,7 s |
| Mandando solo lo que cambia | 1,2 a 1,6 s | 1,0 s | 0,1 s | 41 a 49 | 2,3 a 2,6 s |
| Y pintando solo lo que se mueve | 1,2 a 1,7 s | 0,4 a 0,5 s | 0,1 s | 124 a 132 | 2,8 a 3,2 s |

- Chipnotik (`retro.repinta`, desde eb1a425) rehace solo las ondas, los patrones y la barra, y dice qué trozos son: un cuadro pasa de unos
  21 ms a 4. El dibujo entero se rehace si pasa algo, y una vez por segundo.
- Esos trozos llegan al puente con `amiga.trozos`, y de ellos solo va a la pantalla lo que ha cambiado (`manda_cambios`, en
  `bibliotecas/sdl_puente.c`). En una máquina de verdad, escribir en la tarjeta gráfica puede ser lo más lento, y ahí tendría que notarse
  más; no se ha podido comprobar.
- Mientras se mide el volumen y se busca lo que dura, ya no se pinta más deprisa, porque eso no se ve.
- Con el ordenador que emula muy cargado, estas cuentas salen hasta veinte veces peor: hay que repetirlas.

La 0.3 pintaba 30 veces por segundo costara lo que costara: si un cuadro tarda 33 ms, el procesador no descansa nunca.

Compilar con `-O3` en vez de `-O2`, que es cosa de Pacto, ahorra un 10 % en un SID, entre el 8 y el 12 en ese `.vgm`, PlayStation y X68000, un 4
en Dreamcast, y nada en Super Nintendo ni en los módulos.

Para medirlo: se graba con `graba:` de `pruebas/vivo.py`. En MorphOS no sirve: la misma prueba da entre 40 y 300 ms callados por segundo,
según lo cargado que esté el ordenador.

**Lo menos que mide la ventana.** Lo dice Chipnotik (`retro.ancho_minimo` y `alto_minimo`), y `amiga.minimo` se lo pasa al puente antes de
abrirla. En una pantalla más pequeña, lo que quepa: el dibujo no encoge, y se ve hasta donde llegue. En la 0.4.0 el mínimo era de 320 por
200, y con una canción sonando el programa se cerraba por debajo de 588 de ancho. Se prueba con `pruebas/ventana.c`, que la lleva por
muchos tamaños desde otro programa, **con una canción sonando**: sin ella no se dibuja la barra, que es lo que fallaba.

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
