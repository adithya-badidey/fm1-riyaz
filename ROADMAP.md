# Roadmap

What comes after Riyaz 1.0, roughly in order. These are intentions, not promises, and there are no dates.

Something missing, or something you'd like to help with? [Open an issue](https://github.com/adithya-badidey/fm1-riyaz/issues).

## Next

- **A synthesised tabla,** replacing the sample bank so every sound in Riyaz is synthesised on the FM-1 — continuous
  tuning across any Sa, smoother meend and velocity response, and no sample pack to flash.
- **Two drones and two percussions,** arranged to mirror the FM-1's panel: two drone slots on the upper row (`ENV` and
  `LFO`, each loading a tanpura or a shruti box, with doubling on a single tanpura) and two percussion slots on the
  lower row (`ARP` and `SEQ`), playing together on one shared groove and cycle sequencer (`EDIT`).
- **More percussion, all synthesised and preset-driven:** mridangam, manjira / kartal, and a western drum kit whose
  grooves lock to the taal.
- **A tabla player's review** of the thekas, fills and tihais. If you play, this is the most useful help you can give.

## Later

- **MIDI clock, in and out,** so Riyaz can follow other gear or lead it. Riyaz 1.0 neither reads nor sends MIDI.
- **Low-battery warning.** Riyaz doesn't show the battery's level yet.
- **More taals:** Chautaal, Sooltaal and Pancham Sawari.
- **Presets** for drones, percussion kits and full setups.
- **Percussion strokes as MIDI notes,** for recording into a computer.
- **On-screen help:** hold a button to see what it does.

## Maybe

- **Optional tempo-synced tanpura plucking,** for grooves where locking the drone to the bar feels right.
- **Pakhawaj** (for Dhamar and Chautaal), **dholak** and **ghatam**.
- **Lehra,** for tabla and percussion solo practice.

## Not planned

- **Step-sequencer or taal editors on the FM-1.** Percussion stays preset-driven; taals live as
  [plain text](app/taals/README.md) in the source tree.
- **Loading your own samples.** Moving to full synthesis is the opposite direction.
- **Recording on the FM-1.** Riyaz already records into a computer or phone over USB.
