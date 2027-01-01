# Chipnotik for AmigaOS 4 and MorphOS

**A chip music player for PowerPC Amigas, written in [Pacto](https://github.com/FreeMEM/pacto).**

*[Léelo en español](LEEME.md)*

It takes [Chipnotik](https://github.com/FreeMEM/chipnotik), which plays the music of 8 and 16-bit computers and consoles on Linux,
to AmigaOS 4.1 and MorphOS, with the same code.

## Download

[Releases](https://github.com/FreeMEM/chipnotik-ppc/releases/latest) has one `.lha` for each system. Unpack it, copy the "Chipnotik" drawer
wherever you like and open its icon. To remove it, delete it.

| | AmigaOS 4 | MorphOS |
|---|---|---|
| Needs | 4.1 Final Edition | 3.20 or later |
| For music from the web | [AmiSSL](https://aminet.net/package/util/libs/AmiSSL-v6-OS4) 6.1 or later | nothing else |

**We only try it on an emulator.** What we know of real hardware is that 0.3 runs on a Sam460 with AmigaOS 4, and that Dreamcast music, among the most
demanding, is too much for it. On emulated MorphOS the sound breaks up, apparently because of the emulator
([details](docs/VENTANA_Y_SONIDO.md), in Spanish). If you try it, tell us how it goes in
[Issues](https://github.com/FreeMEM/chipnotik-ppc/issues).

The window is in Spanish for now.

## What it does

- Plays the same formats as Chipnotik 0.4.0, and shows their waves and patterns. MIDI files make no sound.
- Brings the music of [chipnotik.freemem.space](https://chipnotik.freemem.space): search, press and it plays. The connection is encrypted
  and it checks who it is talking to ([how](docs/WEB.md), in Spanish).
- Keeps your favourites and your lists, with songs from the web and from your disk. With an account you have them on the web and on your
  other computers too. It is optional.
- Lets you choose the AHI unit the sound goes through.
- Takes orders through ARexx, so that a browser such as [Tachyon](https://github.com/FreeMEM/tachyon) can hand it a song
  ([commands](docs/AREXX.md), in Spanish).

It comes without songs: there are thousands on [Modland](https://modland.com) and [Aminet](https://aminet.net).

What is missing is in [docs/PLAN.md](docs/PLAN.md) (in Spanish).

## License

[MIT](LICENSE-MIT) or [Apache 2.0](LICENSE-APACHE), at your option.
