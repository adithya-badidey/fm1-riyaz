<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="app/site/wordmark.svg">
    <img src="app/site/wordmark-light.svg" alt="Riyaz" width="280">
  </picture>
</h1>

**Tabla, two tanpuras and a shruti box for the M-VAVE FM-1, all in your Sa.**

Riyaz turns the FM-1 into an accompanist for Indian classical music. Set your shruti, press play and
practice! The drone is in tune, the taal goes round, and when you want a tihai, one key lands it on sam.

![Home: the taal chakra, playing Teentaal](app/docs/img/screen-playing.png) ![The Taal page](app/docs/img/screen-taal.png) ![A tanpura's strings](app/docs/img/screen-tanpura-strings.png)

- **Try it in your browser**, no FM-1 needed: <https://adithya-badidey.github.io/fm1-riyaz/emu/>
- **Install it** from Chrome or Edge, with the FM-1 plugged in: <https://adithya-badidey.github.io/fm1-riyaz/install/>
- **Read the manual**: <https://adithya-badidey.github.io/fm1-riyaz/manual/>
- **Download the firmware file**: [releases](https://github.com/adithya-badidey/fm1-riyaz/releases)

You install it at your own risk. The web installer can also put M-VAVE's own firmware back.

## What it does

- **Tabla:** 15 taals and 58 variations, from Teentaal, Ektaal and Jhaptaal to Rupak, Dhamar and Pashto. The tempo
  runs from 10 to 360 matras a minute, and the theka changes with it: vilambit, madhya or drut.
- **You lead, it follows:** build up over one to four cycles and land a tihai on sam, throw in a mukhda or a laggi, drop
  to sam alone, or stop dead for eight beats. All 27 keys do something, and you can change what.
- **Intensity:** a second dial beside tempo. It fills each matra or thins it out without changing the speed.
- **Two tanpuras,** left and right, with jawari you can shape, four to six strings each, and a page for every part of
  the sound.
- **Shruti box:** 25 reeds over two octaves, with bellows that breathe.
- **One shruti:** a button moves everything a semitone, in just intonation or equal temperament, with A4 from 415 to 466 Hz.
- **The taal chakra:** the whole cycle on screen, with sam, tali and khali, so you always know where you are.
- **USB audio:** record it into a computer or phone over the cable.

The tabla plays real recordings. The tanpuras, the shruti box and the room are synthesised on the FM-1.

## The controls

| | |
|---|---|
| PLAY | Tap: this page's instrument. Hold: everything |
| OCT− / OCT+ | Sa down or up a semitone |
| SELECT · REC | Tempo · tap tempo |
| ALGO (on Home) | Intensity |
| HOME · SEQ · ARP | The chakra · taals and variations · the tabla, played by hand |
| ENV · LFO · EDIT | Tanpura 1 · tanpura 2 · shruti box |
| FX · GLO | The room · Sa, tempo and tuning |
| White keys 1–4, while playing | A tihai after one to four cycles |

The [manual](https://adithya-badidey.github.io/fm1-riyaz/manual/) has the rest.

## Not in this version

- MIDI. Riyaz neither reads nor sends it yet, so it can't follow a clock.
- Your own taals on the device. The taals are [plain text in Bhatkhande notation](app/taals/README.md), so adding one
  means building the firmware.
- A review by a tabla player. If a theka, fill or tihai is wrong,
  [please say so](https://github.com/adithya-badidey/fm1-riyaz/issues).

## Building and testing

Riyaz is an app on [fm1-base](https://github.com/charlesvestal/fm1-base), a git submodule in `base/`, so clone with
`--recursive`. fm1-base's README covers the toolchain.

```
sh tests/run_unit.sh      # the instruments and the taal engine
sh tests/run_tests.sh     # the whole app in a simulator
./build.sh                # app/build/riyaz.fwsc
```

[DESIGN.md](DESIGN.md) explains how it is put together.

## Credits and licence

The name is set in Rozha One by the Indian Type Foundry (SIL OFL 1.1). Built on fm1-base by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita
(Hügelton Instruments). The tabla recordings are mmiron's, released under CC0 ([SOUNDS.md](SOUNDS.md)).

GPL-3.0-only. M-VAVE and FM-1 are trademarks of their owners; Riyaz is not affiliated with M-VAVE.
