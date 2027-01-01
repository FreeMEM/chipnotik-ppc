# Chipnotik para AmigaOS 4 y MorphOS

**Un reproductor de música de chip para Amigas con PowerPC, escrito en [Pacto](https://github.com/FreeMEM/pacto).**

*[Read it in English](README.md)*

Lleva [Chipnotik](https://github.com/FreeMEM/chipnotik), que toca en Linux la música de los ordenadores y consolas de 8 y 16 bits,
a AmigaOS 4.1 y MorphOS, con el mismo código.

## Bajarlo

En [Releases](https://github.com/FreeMEM/chipnotik-ppc/releases/latest) hay un `.lha` para cada sistema. Se descomprime, se copia el cajón
"Chipnotik" donde se quiera y se abre su icono. Para quitarlo, se borra.

| | AmigaOS 4 | MorphOS |
|---|---|---|
| Hace falta | 4.1 Final Edition | 3.20 o posterior |
| Para la música de la web | [AmiSSL](https://aminet.net/package/util/libs/AmiSSL-v6-OS4) 6.1 o posterior | nada más |

**Aquí solo se prueba en un emulador.** De máquinas de verdad se sabe que la 0.3 funciona en una Sam460 con AmigaOS 4, y que la música de Dreamcast, que
es de la que más pide, no le da tiempo a tocarla. En el MorphOS emulado el sonido se corta, al parecer por el emulador
([detalles](docs/VENTANA_Y_SONIDO.md)). Si lo pruebas, cuenta cómo va en [Issues](https://github.com/FreeMEM/chipnotik-ppc/issues).

## Qué hace

- Toca los mismos formatos que Chipnotik 0.4.0, y enseña sus ondas y sus patrones. Los MIDI no suenan.
- Trae la música de [chipnotik.freemem.space](https://chipnotik.freemem.space): se busca, se pulsa y suena. La conexión va cifrada y se
  comprueba con quién se habla ([cómo](docs/WEB.md)).
- Guarda tus favoritas y tus listas, con canciones de la web y de tu disco. Con una cuenta las tienes también en la web y en tus otros
  ordenadores. No es obligatoria.
- Deja elegir la unidad de AHI por la que suena.
- Se deja mandar por ARexx, para que un navegador como [Tachyon](https://github.com/FreeMEM/tachyon) le pase una canción
  ([órdenes](docs/AREXX.md)).

Viene sin canciones: hay miles en [Modland](https://modland.com) y en [Aminet](https://aminet.net).

Lo que falta está en [docs/PLAN.md](docs/PLAN.md).

## Licencia

[MIT](LICENSE-MIT) o [Apache 2.0](LICENSE-APACHE), a elegir.
