# Sounds

Riyaz's tanpuras, shruti box and reverb are synthesised in code. The tabla plays recordings:

| What | Source | Author | Licence |
|---|---|---|---|
| Tabla strokes (Na, Tun, Te, Re, Tas, Ghe, Ke and stand-ins for Tin and Kat) | ["tabla bols", Freesound pack 8162](https://freesound.org/people/mmiron/packs/8162/) | mmiron | CC0 1.0 (public domain) |

The recordings are trimmed, resampled to 32 kHz and coded as 4-bit ADPCM by `tools/pack_bank.py`
(`app/sounds/manifest.txt` says which file plays which stroke). A build without them uses synthesised stand-in strokes.
