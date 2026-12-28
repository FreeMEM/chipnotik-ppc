# Chipnotik para AmigaOS 4 y MorphOS

**Un reproductor de música de chip para Amigas con PowerPC, escrito en [Pacto](https://github.com/FreeMEM/pacto).**

*[Read it in English](README.md)*

Lleva [Chipnotik](https://github.com/FreeMEM/chipnotik), que toca en Linux la música de los ordenadores y consolas de 8 y 16 bits,
a AmigaOS 4.1 y MorphOS, con el mismo código.

## Cómo va

Acaba de empezar: todavía no hay nada que descargar. Una primera prueba pasa canciones a WAV en AmigaOS 4 y MorphOS emulados, y
suenan igual que en Linux ([cómo](docs/CAMINO_CORTO.md)); es un rodeo, y el programa sale enorme. Pacto aún no sabe hacer programas para PowerPC, y esa es la parte grande del
trabajo. Los pasos están en [docs/PLAN.md](docs/PLAN.md).

## Qué hará

- Tocar los mismos formatos que Chipnotik, hasta donde llegue la CPU de cada máquina.
- Dejarse mandar por ARexx, para que un navegador como [Tachyon](https://github.com/FreeMEM/tachyon) le pase una canción.

Viene sin canciones: hay miles en [Modland](https://modland.com) y en [Aminet](https://aminet.net).

## Licencia

[MIT](LICENSE-MIT) o [Apache 2.0](LICENSE-APACHE), a elegir.
