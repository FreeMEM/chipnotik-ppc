# Chipnotik for AmigaOS 4 and MorphOS

**A chip music player for PowerPC Amigas, written in [Pacto](https://github.com/FreeMEM/pacto).**

*[Léelo en español](LEEME.md)*

It takes [Chipnotik](https://github.com/FreeMEM/chipnotik), which plays the music of 8 and 16-bit computers and consoles on Linux,
to AmigaOS 4.1 and MorphOS, with the same code.

## Status

Just started: there is nothing to download yet. A first test turns songs into WAV files on emulated AmigaOS 4 and MorphOS, and
they sound the same as on Linux ([how](docs/CAMINO_CORTO.md), in Spanish); it is a detour, and the program comes out huge. Pacto cannot build PowerPC programs so far, and that is the big part of the job.
The steps are in [docs/PLAN.md](docs/PLAN.md) (in Spanish).

## What it will do

- Play the same formats as Chipnotik, as far as each machine's CPU allows.
- Take orders through ARexx, so that a browser such as [Tachyon](https://github.com/FreeMEM/tachyon) can hand it a song.

It comes without songs: there are thousands on [Modland](https://modland.com) and [Aminet](https://aminet.net).

## License

[MIT](LICENSE-MIT) or [Apache 2.0](LICENSE-APACHE), at your option.
