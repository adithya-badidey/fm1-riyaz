# Roadmap

Ideas and plans after Riyaz 1.0, broken down by **importance** and **effort** rather than fixed release buckets. These are intentions, not promises, and there are no dates.

Something missing, or something you'd like to help with? [Open an issue](https://github.com/adithya-badidey/fm1-riyaz/issues).

## Planned & considered

| Item | Importance | Effort |
|---|---|---|
| **Synthesised tabla** — replace the sample bank with real-time physical/modal synthesis so every sound in Riyaz is synthesised on the FM-1 (continuous tuning across any Sa, smoother meend and velocity response, and no sample pack to flash). | High | Large |
| **Two-drone, two-percussion layout** — mirror the FM-1's panel with two drone slots on the upper row (`ENV` and `LFO`, each loading a tanpura or shruti box, with doubling on a single tanpura) and two percussion slots on the lower row (`ARP` and `SEQ`), sharing one groove and cycle sequencer (`EDIT`). | High | Large |
| **Mridangam, manjira / kartal, and a western drum kit** — all synthesised and preset-driven, locking to the shared taal and meter so Indian and western percussion can play solo or layered together. | High | Large |
| **A tabla player's review** of the thekas, fills and tihais. If you play, this is the most useful help you can give. | High | Ongoing |
| **Low-battery warning** — show the FM-1's battery level before it cuts out. | Medium | Small |
| **More taals** — Chautaal, Sooltaal and Pancham Sawari. | Medium | Small |
| **Percussion strokes as MIDI notes** — send played strokes over USB/BLE MIDI for recording into a computer. | Medium | Small |
| **MIDI clock, in and out** — follow external gear or lead it (Riyaz 1.0 neither reads nor sends MIDI). | Medium | Medium |
| **Presets** — save and recall setups for drones, percussion kits and full sessions. | Medium | Medium |
| **On-screen help** — hold a button to see what it does. | Low | Small |
| **Optional tempo-synced tanpura plucking** — lock the drone cycle to the bar for grooves where that feels right. | Low | Small |
| **Pakhawaj, dholak and ghatam** — additional synthesised Indian percussion engines (Pakhawaj for Dhamar and Chautaal). | Low | Medium |
| **Lehra** — melodic cycle accompaniment for tabla and percussion solo practice. | Low | Large |

## Not planned

- **Step-sequencer or taal editors on the FM-1.** Percussion stays preset-driven; taals live as [plain text](app/taals/README.md) in the source tree.
- **Loading your own samples.** Moving to full synthesis is the opposite direction.
- **Recording on the FM-1.** Riyaz already records into a computer or phone over USB.
