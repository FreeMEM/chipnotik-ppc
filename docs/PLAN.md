# Plan

Meta: Chipnotik entero en AmigaOS 4.1 y MorphOS, y que Tachyon le pase las canciones que se pulsen en una web.

1. **Que suene algo, por el camino corto.** *Hecho, en máquinas emuladas.* Chipnotik compilado a WebAssembly, pasado a C con `wasm2c` y compilado con el gcc de cada sistema: de una canción a un WAV, sin ventana. Suena igual que en Linux. Es solo un paso intermedio: el programa sale enorme. Resultados y trampas, en [CAMINO_CORTO.md](CAMINO_CORTO.md).
2. **Que Pacto genere PowerPC.** *Primera versión, en máquinas emuladas.* Pacto da el programa directamente, y suena igual que en Linux. Su biblioteca de apoyo, que está en Rust, se ha reescrito en C para estos sistemas. Resultados, en [PACTO_DIRECTO.md](PACTO_DIRECTO.md).
3. **Medir.** Cuánta CPU pide cada máquina imitada. Decide qué consolas se dejan fuera. Necesita una máquina real.
4. **Sonido en directo** por AHI, y ventana. *Hecho, en máquinas emuladas.* La ventana de Chipnotik funciona en los dos sistemas, sin SDL. En AmigaOS 4 suena igual que en Linux; en el MorphOS emulado se corta, y parece cosa del emulador. Resultados, en [VENTANA_Y_SONIDO.md](VENTANA_Y_SONIDO.md).
5. **Que se deje mandar.** *Hecho, en máquinas emuladas.* Un puerto ARexx con las mismas órdenes que el de 68k. Es lo que usará Tachyon. Las órdenes, en [AREXX.md](AREXX.md).
6. **La música de la web, dentro del programa.** *Hecho, en máquinas emuladas.* Cómo, en [WEB.md](WEB.md). Es como en el Chipnotik de Linux: una ventana con dos sitios, "Tu música" y "En la web", con la misma lista, el mismo buscador y los mismos mandos.
   - Al pulsar una canción se baja y suena. Lo bajado se guarda en la carpeta de música, en "de la web", con las carpetas de Modland; si pide ficheros de al lado, se bajan también. Se pide poco y con pausas.
   - Los filtros los da la web.
   - Las demos son vídeos: se abren en el navegador del sistema.
   - Lo que habla con la web sale de Chipnotik. Lo de aquí es el https de cada sistema: AmiSSL en AmigaOS 4 y la OpenSSL de MorphOS.
7. **Una versión que se pueda bajar.** *Desde la 0.3.0.* Un `.lha` para cada sistema, que hace `paquete.sh`. Lo siguiente es probarla en máquinas de verdad.
8. **La 0.3.1.** *Hecha, en máquinas emuladas.* Las canciones de Silmarils (`.mok`) cerraban la 0.3.0: llevan tres voces, y Chipnotik leía cuatro. Aquí se arregla lo que pasa cuando el programa falla, probado con una de esas canciones en los dos emuladores:
   - El aviso echaba la culpa al cajón de la música. Ahora dice qué ha fallado y deja abrirlo otra vez.
   - La ventana se quedaba en pantalla sin dueño, y la colección, abierta: no se podía volver a entrar sin reiniciar la máquina. Ahora se cierran.
9. **La cuenta de la web.** *Hecha; probada en los dos sistemas, emulados, contra una web de mentira.* El programa enseña un código, la persona dice que sí en la web, y llega una llave con la que se ven y se cambian sus favoritas y sus listas. El protocolo y la ventana son de Chipnotik (`docs/CUENTA.md`).
   - Lo de aquí es mandar la llave y guardarla: `red_puente.c` y `descarga.c`. La parte que habla con la web se ha probado en Linux con `pruebas/descarga.py`.
   - La llave se guarda en `ENVARC:Chipnotik/cuenta`: ni en la carpeta de la música ni en la del programa, que son las que se copian a otros. En un Amiga cualquier programa puede leer cualquier fichero; no hay manera de evitarlo. Si se pierde, se quita desde el perfil de la web.
   - Visto en los dos: conectarse, seguir conectado al volver a abrir y que quiten la llave desde la web. Solo en AmigaOS 4: desconectarse. Solo en MorphOS: una lista hecha sin conexión se guarda y se manda al volver.
   - Falta: con la cuenta y la web de verdad.
   - Las listas cambian de diseño en todos los Chipnotik: "Buscar" para la web y "Tu biblioteca" para lo de cada uno, con una sola "Favoritas" y un solo juego de listas que mezcla canciones de la web y ficheros. Funciona sin cuenta y sin conexión, y se iguala con la web al volver. Aquí la ventana es la misma de Chipnotik, así que ha llegado con su código.
10. **Elegir la unidad de AHI.** *Hecho; visto y grabado en los dos sistemas, emulados.* En las preferencias del programa, de la 0 a la 3, cada una con el nombre del modo que tenga puesto en las preferencias de AHI. Sirve para que la música vaya por unos auriculares, también los de Bluetooth que pongan su propio modo en AHI, y lo demás por los altavoces.
   - Se cambia sonando y sin perder la cola: `sdl_puente.c`. Si la nueva no suena, vuelve a la que había. Al arrancar se prueba la guardada, luego la 0, y luego las otras. Abrirla no basta: AHI abre una unidad con un modo que no existe y falla después, así que antes se le manda un silencio corto.
   - Las preferencias se guardan en `ENVARC:Chipnotik/preferencias`: `sistema_puente.c`. Leer eso y el fichero de AHI está probado en Linux, también con ficheros estropeados: `pruebas/sistema.c`.
   - Con Bluetooth no se ha probado, y no se dice que funcione hasta que alguien lo oiga en su máquina.
11. **La ficha para Hangar.** *Hecha.* Cada paquete lleva `Chipnotik.readme`, que hace `paquete.sh` con `paquete/ficha.txt`. Sale en la próxima versión.
12. **Que se actualice solo.** *Por hacer, detrás de la cuenta.* Como Tachyon (`lib/actualizar.dash`), con lo que cambia aquí:
   - Como mucho una vez al día pregunta a GitHub si hay versión nueva, y enseña un botón. Se puede apagar. Sin red, o sin AmiSSL, no dice nada.
   - Aquí hay dos ejecutables, el lanzador y el programa, y a veces cambian los dos. Por eso no se firma cada uno: se firma una lista por sistema, con una línea por fichero (nombre, tamaño y suma), y su `.sig` lleva la firma Ed25519. Es pequeña, y se comprueba antes de bajar lo grande. El formato es el mismo que en chipnotik-68k, y está en su `docs/ACTUALIZAR.md`. Aquí las listas se llaman `Chipnotik-amigaos4.version` y `Chipnotik-morphos.version`.
   - La lista empieza por el nombre del programa, el sistema y la versión, por ejemplo `chipnotik ppc-morphos 0.4.0`. Así una actualización de otro sistema, o de otro programa que use la misma llave, no vale aunque la firma sea buena. Tampoco una versión igual o más vieja que la que hay.
   - Se comprueba todo antes de tocar nada: firma, tamaños, que sean ejecutables de este sistema. Los dos de antes se quedan como `.previo`, y si algo falla a medias se vuelve a ellos. No como `.old`: Hangar guarda así lo que pisa, y al quitar el programa lo volvería a poner. Los borra el nuevo al cerrarse bien la primera vez.
   - La firma la comprueba la biblioteca de cifrado de cada sistema, la misma de la conexión.
   - La llave de firmar la crea y la guarda el usuario. En el repositorio, solo la pública.
13. **Ofrecer el Hangar del sistema al instalar.** *A la espera* de que haya uno que vaya bien en AmigaOS 4 y en MorphOS. Hoy el paquete se descomprime y ya está: haría falta un instalador, o que lo ofrezca el lanzador la primera vez.

## Seguridad de la conexión

- Solo https y comprobando el certificado. Si no se puede comprobar, no se conecta y se explica.
- Nada de lo que llega es de fiar: tope de tamaño para cada respuesta y cada fichero, y se comprueban líneas, números y longitudes.
- La llave de la cuenta va en una cabecera, solo a `https://chipnotik.freemem.space` y nunca a otra dirección aunque la web lo pida. Si `CHIPNOTIK_WEB` dice otra web, se usa otra llave.
- Nombres de fuera: ni `..`, ni rutas absolutas, ni dos puntos (`SYS:` es una ruta), ni caracteres de control. Solo se escribe dentro de "de la web", y nunca encima de otro fichero.
- Lo bajado son datos: el código que traen algunas canciones solo corre en el procesador imitado, nunca en la máquina.
- A Tachyon o al navegador solo se le pasan direcciones hechas con un número comprobado, nunca una orden de shell con textos de fuera.
- El puerto ARexx tampoco se fía de lo que recibe.
- Las comprobaciones de límites de memoria no se quitan.
- Ni claves ni contraseñas en el repositorio, y el programa no guardará la contraseña de nadie.
- Se prueba con respuestas estropeadas, cortadas y enormes, además de con las buenas.
