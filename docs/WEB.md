# La música de la web (paso 6)

"Buscar" y la cuenta son las de Chipnotik: lo que se pide y cómo lo entiende está en su `ventana/enlinea.pacto`. Aquí solo está lo de
debajo, en el sitio de libcurl:

| Fichero | Qué hace |
|---|---|
| `bibliotecas/red_puente.c` | Dos procesos aparte, para que nada pare el sonido ni la ventana: uno para la web y otro para Modland, que espera medio segundo entre fichero y fichero |
| `bibliotecas/descarga.c` | La conexión, el cifrado y lo justo de HTTP/1.1 |
| `bibliotecas/freno.c` | Cuánto hay que dejar en paz a quien dice que se le pide demasiado |
| `bibliotecas/escena_puente.c` | Abre los vídeos de demos en el navegador, con una dirección hecha con un número comprobado |

El cifrado es el de cada sistema: AmiSSL 6.1 o posterior en AmigaOS 4, que hay que instalar, y `openssl4.library` en MorphOS, que la trae.

## Lo que no se cree

- Solo https, TLS 1.2 o 1.3, y con el certificado comprobado contra las autoridades del sistema y el nombre de la máquina. Si no se puede
  comprobar, no se pide nada y se dice por qué. Al no valer la fecha, pregunta por el reloj del ordenador.
- Tope para lo que ocupa cada respuesta, para sus cabeceras y para lo que tarda: 15 segundos para conectar, 25 sin que llegue nada y 15
  minutos en total. Una respuesta cortada no vale. Comprimida, tampoco: no se pide.
- Como mucho, tres veces a otro sitio, y nunca de https a http.
- Lo bajado va dentro de "de la web". Los nombres los comprueba Chipnotik, y la llave de disco de Pacto otra vez: ni `..`, ni `/` delante,
  ni dos puntos.

## Con calma

Modland es de todos. Si contesta 429 o 503, no se le pide nada más hasta que pase lo que diga, y como poco cinco minutos, el doble cada vez
seguida hasta dos horas. Lo que estaba en la fila tampoco sale, y la ventana dice cuánto falta. Es lo mismo que hace Chipnotik en Linux. Si
da una fecha, se cuenta desde la de su respuesta, porque el reloj de aquí puede estar mal. A Modland el programa se le presenta con la
dirección de la web, para que sepa a quién preguntar.

`CHIPNOTIK_WEB` cambia la dirección de la web, para probar. Sin cifrar solo vale una de este ordenador, o la del que lleva dentro al
emulador (10.0.2.2):

    SetEnv CHIPNOTIK_WEB http://10.0.2.2:3470

## Lo probado

- `pruebas/descarga.py`, en Linux y con AddressSanitizer: 472 respuestas, casi todas malas (certificados de otro, caducados o sin firmar,
  cortadas, enormes, que mienten en el largo, y 300 al azar). Ninguna mala se da por buena, y ninguna lo tira.
- `pruebas/freno.c`: en Linux, las cuentas de las pausas; en los dos sistemas, emulados, el puente entero contra `pruebas/freno_web.py`, que
  pide calma. Nunca contra Modland.
- En los dos sistemas, emulados: la lista de la web, bajar y tocar una canción, el aviso al medio minuto de escucharla y abrir un vídeo.
- La cuenta, en los dos y contra una web de mentira (la de `pruebas/cuenta.sh` de Chipnotik): conectarse, guardar la llave, traer las
  listas, seguir conectado al volver a abrir, y borrar la llave si la web dice que ya no vale.
- También en los dos, con `pruebas/descarga.c`: seis bajadas seguidas por https con certificados de verdad, un certificado que no firma
  nadie, un nombre que no existe y, en AmigaOS 4, sin AmiSSL.

## Trampas

- Abrir una página con el "URL:" de AmigaOS 4 no vuelve hasta que se contesta con qué navegador, si lo pregunta: la ventana y la música se
  paraban. La abre otro proceso.
- El reloj salta: AmigaOS 4 se pone en hora por la red poco después de arrancar, y una hora atrás. La primera descarga fallaba siempre,
  porque la espera se medía con él. Ahora los saltos no cuentan.
- En MorphOS las funciones de OpenSSL buscan su biblioteca con `_fetch_OpenSSL4Base`: cada proceso abre la suya y la deja en su
  `tc_UserData`.
- El primer cifrado tarda bastante en el MorphOS emulado, hasta 20 segundos. Los siguientes, uno.
