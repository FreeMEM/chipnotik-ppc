# Chipnotik for AmigaOS 4 and MorphOS

**A chip music player for PowerPC Amigas, written in [Pacto](https://github.com/FreeMEM/pacto).**

*[Léelo en español](LEEME.md)*

It takes [Chipnotik](https://github.com/FreeMEM/chipnotik), which plays the music of 8 and 16-bit computers and consoles on Linux,
to AmigaOS 4.1 and MorphOS, with the same code.

## Status

There is nothing to download yet. Chipnotik already opens, with its window, on emulated AmigaOS 4 and MorphOS, compiled by Pacto
straight to PowerPC. On AmigaOS 4 it sounds the same as on Linux; on emulated MorphOS live sound breaks up, apparently because of the
emulator ([details](docs/VENTANA_Y_SONIDO.md), in Spanish). It has not been tried on real hardware. The steps are in
[docs/PLAN.md](docs/PLAN.md) (in Spanish).

## What it will do

- Play the same formats as Chipnotik, as far as each machine's CPU allows.
- Take orders through ARexx, so that a browser such as [Tachyon](https://github.com/FreeMEM/tachyon) can hand it a song.

It comes without songs: there are thousands on [Modland](https://modland.com) and [Aminet](https://aminet.net).

## License

[MIT](LICENSE-MIT) or [Apache 2.0](LICENSE-APACHE), at your option.
