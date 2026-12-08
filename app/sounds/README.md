# The tabla's sounds

`manifest.txt` says which recording plays each stroke. `tools/pack_bank.py` (run by the build, fm1.toml `gen`) packs
them into the sample bank that goes in the FM-1's resource region: 32 kHz, 4-bit IMA ADPCM, at most 276 KB.

## The recordings

"tabla bols" by **mmiron**, Freesound pack 8162, released under **CC0** (public domain):
https://freesound.org/people/mmiron/packs/8162/

Download the pack (Freesound needs a free account), unzip it, and put its 26 `.wav` files in `app/sounds/mmiron/`
(the names as Freesound gives them: `na.wav`, `ghe_4.wav`, `te_(ne).wav`...). Then build.

Until the recordings are there, the packer makes stand-in strokes (synthesised) so the firmware builds and the tabla
plays; the Home screen says "STAND-IN TABLA" while it does.
