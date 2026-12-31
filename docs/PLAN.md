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
9. **La cuenta de la web.** *Escrito el lado de aquí; sin ejecutar todavía en ninguno de los dos sistemas.* El programa enseña un código, la persona dice que sí en la web, y llega una llave con la que se ven y se cambian sus favoritas y sus listas. El protocolo y la ventana son de Chipnotik (`docs/CUENTA.md`).
   - Lo de aquí es mandar la llave y guardarla: `red_puente.c` y `descarga.c`. La parte que habla con la web se ha probado en Linux con `pruebas/descarga.py`.
   - La llave se guarda en `ENVARC:Chipnotik/cuenta`: ni en la carpeta de la música ni en la del programa, que son las que se copian a otros. En un Amiga cualquier programa puede leer cualquier fichero; no hay manera de evitarlo. Si se pierde, se quita desde el perfil de la web.
   - Falta: construirlo con el Chipnotik que traiga la cuenta, y probar en los dos sistemas conectarse, cambiar algo, que quiten la llave desde la web y desconectarse.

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
