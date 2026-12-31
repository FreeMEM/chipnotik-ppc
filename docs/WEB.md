# La música de la web (paso 6)

La pestaña "En la web" es la de Chipnotik: lo que pide y cómo lo entiende está en su `ventana/enlinea.pacto`. Aquí solo está lo de
debajo, en el sitio de libcurl:

| Fichero | Qué hace |
|---|---|
| `bibliotecas/red_puente.c` | Dos procesos aparte, para que nada pare el sonido ni la ventana: uno para la web y otro para Modland, que espera medio segundo entre fichero y fichero |
| `bibliotecas/descarga.c` | La conexión, el cifrado y lo justo de HTTP/1.1 |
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

`CHIPNOTIK_WEB` cambia la dirección de la web, para probar. Sin cifrar solo vale una de este ordenador, o la del que lleva dentro al
emulador (10.0.2.2):

    SetEnv CHIPNOTIK_WEB http://10.0.2.2:3470

## Lo probado

- `pruebas/descarga.py`, en Linux y con AddressSanitizer: 361 respuestas, casi todas malas (certificados de otro, caducados o sin firmar,
  cortadas, enormes, que mienten en el largo, y 300 al azar). Ninguna mala se da por buena, y ninguna lo tira.
- En los dos sistemas, emulados: la lista de la web, bajar y tocar una canción, el aviso al medio minuto de escucharla y abrir un vídeo.
- También en los dos, con `pruebas/descarga.c`: seis bajadas seguidas por https con certificados de verdad, un certificado que no firma
  nadie, un nombre que no existe y, en AmigaOS 4, sin AmiSSL.

## Trampas

- El reloj salta: AmigaOS 4 se pone en hora por la red poco después de arrancar, y una hora atrás. La primera descarga fallaba siempre,
  porque la espera se medía con él. Ahora los saltos no cuentan.
- En MorphOS las funciones de OpenSSL buscan su biblioteca con `_fetch_OpenSSL4Base`: cada proceso abre la suya y la deja en su
  `tc_UserData`.
- El primer cifrado tarda bastante en el MorphOS emulado, hasta 20 segundos. Los siguientes, uno.
