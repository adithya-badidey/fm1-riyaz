# RIYAZ

Riyaz turns the M-VAVE FM-1 into an Indian classical accompaniment box for daily *riyaz* and live performance: a sampled **tabla** playing traditional taals with variations, fills, high-intensity *tihais* and humanised feel, **two synthesised tanpuras** with continuous overtone shimmer and *jawari*, and a **synthesised shruti box** — all tuned together to your **Sa** in Just Intonation or Equal Temperament.

![Riyaz playing Teentaal at tempo 160 in C#: the 16-matra taal chakra with DHIN in the centre, all four instrument chips lit in the header, intensity at 50, and bayan and dayan meters active](manual/img/screen-playing.png "Riyaz on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the web installer can put M-VAVE's stock firmware back at any time.

- [Try it in the browser](emu/). Play Riyaz directly in your browser with sound — the same C DSP and sequencer running in WebAssembly.
- [Install](install/) it from Chrome or Edge over USB-C using Web MIDI.
- Read the [Manual](manual/) for a complete guide to the panel map, live tabla & tihai keys, tanpuras, shruti box, tap tempo and global tuning.
- [Download {{PKG}}](firmware/{{PKG}}) for the command-line installer: `python3 base/tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/adithya-badidey/fm1-riyaz) is licensed under GPL-3.0-only and built on fm1-base and felucca-bsp.

M-VAVE and FM-1 are trademarks of their owners. Riyaz is an independent community firmware and is not affiliated with M-VAVE.
