---
title: "Riyaz: FM-1 accompaniment firmware, software design"
status: accepted            # draft | in-review | accepted | superseded
mode: design             # design | review | as-built
scope: "whole firmware: tabla taal sequencer, tanpura, shruti drone"
version: 1.7.0
authors: []
reviewers: []
created: 2026-12-05
updated: 2026-12-08
repo: "github.com/adithya-badidey/fm1-riyaz (private)"
supersedes: null
changelog:
  - { version: 0.1.0, date: 2026-12-05, change: "First draft" }
  - { version: 1.0.0, date: 2026-12-05, change: "Sections 1-11 agreed with the owner" }
  - { version: 1.1.0, date: 2026-12-05, change: "New Section 7, User interface, from the wireframes; later sections renumbered" }
  - { version: 1.2.0, date: 2026-12-06, change: "Section 7.1: 12 px minimum text on the device type scale; tag line folded into the page and footer" }
  - { version: 1.3.0, date: 2026-12-07, change: "Section 7: answers to Q-28, Q-30, Q-32 to Q-35; intensity dial and build-up keys proposed (7.4), Q-36 to Q-39" }
  - { version: 1.4.0, date: 2026-12-07, change: "Section 7.4: white keys 1-8 are tihai keys (TIHAI black key removed); Q-36 to Q-39 answered; Q-40" }
  - { version: 1.5.0, date: 2026-12-07, change: "Q-40: the tempo picks a variation's laya version. Intensity, tihai keys and laya versions carried into Sections 2, 3, 5, 6 and 12 (FR-50 to FR-52)" }
  - { version: 1.6.0, date: 2026-12-08, change: "Q-29: one Home. Q-31: ENV and LFO with a tanpura Link (FR-53). All Section 7 questions answered" }
  - { version: 1.7.0, date: 2026-12-08, change: "Section 7, User interface, agreed" }
sections:                # todo | draft | agreed. Move on only once a section is agreed.
  context: agreed
  goals-and-requirements: agreed
  domain: agreed
  architecture: agreed
  modules: agreed
  flows: agreed
  ui: agreed
  data: agreed
  cross-cutting: agreed
  decisions: agreed
  risks: agreed
  plan: agreed
  review: todo
---

# Riyaz

Riyaz is a firmware for the M-VAVE FM-1 that turns it into an accompaniment box for Indian classical soloists, practising alone or on stage: a sampled tabla playing 15 taals with 5+ variations each (fills and tihais landing on sam, humanised so it never sounds mechanical), two synthesised tanpuras and a synthesised shruti box, all tuned to one Sa, deeply shapeable, and in sync with other gear over MIDI. The idea that shapes the design: **sound happens only in the audio render and the UI only ever sets parameters**, so timing is sample-accurate and every knob, preset and save works the same way. It is built on fm1-base, under GPL-3.0, with a LOOM-8-style UI.

<details>
<summary><b>Contents</b></summary>

1. [Context and problem](#1-context-and-problem)
2. [Goals and requirements](#2-goals-and-requirements)
3. [Domain model](#3-domain-model)
4. [Architecture](#4-architecture)
5. [Module design](#5-module-design)
6. [Key flows](#6-key-flows)
7. [User interface](#7-user-interface)
8. [Data and state](#8-data-and-state)
9. [Cross-cutting concerns](#9-cross-cutting-concerns)
10. [Decisions](#10-decisions)
11. [Risks and open questions](#11-risks-and-open-questions)
12. [Delivery plan](#12-delivery-plan)
13. [Review](#13-review)
14. [Glossary and references](#14-glossary-and-references)

</details>

---

## 1. Context and problem

Riyaz turns the FM-1 into an accompaniment box for an Indian classical soloist, practising alone or performing: tabla theka, tanpura and shruti box, tuned to their Sa and ready in seconds. Nine jobs, all core, including editable thekas, deeply tunable drones and MIDI sync.

<details><summary><b>✅ Agreed</b> · show section</summary>

A singer or instrumental soloist practising or performing Indian classical music needs a steady accompaniment: a tabla theka that keeps the taal cycle, and a drone that fixes Sa. Today that means a phone app, a laptop, or an electronic tabla and tanpura box. This firmware turns the M-VAVE FM-1 into that box: one device, physical controls, no screen to unlock.

### 1.1 Problem statement

A soloist practising alone needs the taal cycle and the drone to be always there, steady and in tune, while their hands and attention stay on their own playing. Phone apps get interrupted by notifications and touch screens that are fiddly mid-song. Dedicated electronic tabla and tanpura boxes cost a lot, offer a fixed set of thekas, and rarely let you edit or add your own. Getting a variation, a new laya or an unusual taal usually means a different app or device.

### 1.2 Users

| User | Situation | What they need | Priority |
|---|---|---|---|
| Soloist practising alone (vocalist, sitar, flute, violin…) | Daily riyaz at home, at slow to fast tempos | Theka and drone that start in seconds, tuned to their Sa, tempo easy to nudge, readable at a glance | Primary |
| Soloist performing | A small concert or a recording without a live tabla player, often alongside other gear or a DAW | The right taal and variation, fills and changes on cue, sound good enough for an audience, MIDI sync | Primary |

### 1.3 Jobs to be done

| ID | Scope | When… | I want to… | So I can… |
|---|---|---|---|---|
| J-1 | Core | I sit down to practise | have the drone and theka playing, tuned to my Sa, within seconds of switching on | start singing or playing without setup |
| J-2 | Core | I practise a composition in a particular taal and laya | pick the taal, its variation and the tempo | practise in the cycle the piece needs |
| J-3 | Core | my practice speeds up or slows down | change the tempo smoothly without stopping | follow vilambit to madhya to drut |
| J-4 | Core | I lose my place in the cycle | see where sam, tali and khali are and which matra is playing | come back to sam on time |
| J-5 | Core | a theka I need isn't built in, or I want my guru's version | edit an existing theka or write a new taal, and keep it | practise with the exact accompaniment I need |
| J-6 | Core | I want the tanpura to suit my voice or the raga | tune it deeply as an instrument of its own: each string's note and fine tuning, pluck order and speed, jawari, brightness, decay, levels | get a tanpura that supports my tone |
| J-9 | Core | I want a sustained drone, alone or under the tanpura | tune the shruti box deeply as an instrument of its own: which reeds sound, their notes and fine tuning, the bellows' breathing, tone, level | get a steady reed drone that fits the raga |
| J-7 | Core | I reach the end of a phrase or a tihai | trigger a fill, or switch variation, landing on sam | make the accompaniment feel alive |
| J-8 | Core | I play with a DAW or other gear | send and follow MIDI clock and start/stop | record or sync the accompaniment |

### 1.4 Prior art and current state

| Prior art | What it gets right | Where it falls short |
|---|---|---|
| Electronic tabla and tanpura boxes (Radel, Sangeet Shruti and similar) | Dedicated hardware, simple knobs, reliable, tuned to any Sa | Fixed thekas, few variations, no editing, costly |
| Phone and tablet apps (iTablaPro, Tanpura Droid, tanpura.online and similar) | Many taals, good sound, often editable | A phone mid-practice: notifications, touch-only controls, battery, small text at a distance |
| A live tabla player | Musical, responsive, real | Not available for daily practice |
| FM-1 community firmwares (Del Rio: world percussion with a tanpura and shruti box; DABKE: maqam with rhythms and a drone; drone firmwares such as FRASIL and Niagara Drift) | Show that a step sequencer on the white keys plus a drone works on this device, and how firmware is shared through the hub | None covers tabla, taal structure (sam, tali, khali) or Indian thekas |

### 1.5 Constraints

| Constraint | Why it holds |
|---|---|
| Runs on the M-VAVE FM-1 (JieLi AC791N): 240x240 colour screen, 27 keys with velocity and pressure (16 white, 11 black), 14 buttons, 7 encoders, MASTER knob, speaker and headphones, MIDI over USB, Bluetooth and TRS in | It's the target hardware |
| About 96 KB of main RAM plus a 336 KB buffer pool, no external RAM; about 350-400 KB of flash available for sound data outside the code | The chip's memory; it limits sample length, quality and polyphony |
| 44.1 kHz audio output | Fixed by the platform |
| Built on fm1-base (MPL-2.0), on felucca-bsp | Gives screen, keys, audio, MIDI, storage, a Mac simulator and a browser emulator; avoids writing a hardware layer |
| Firmware licence GPL-3.0 | The owner's choice; matches most hub firmwares |
| Tabla from samples (CC0 or otherwise freely licensed, every file's licence declared); tanpura and shruti box synthesised (see D-1) | The owner's choice; the Firmware Hub requires declared sound rights. Synthesis is the fallback for tabla too if samples prove limiting |
| Must work on both FM-1 flash chips (P25Q80 0x856014 and UC25HQ80 0xB36014) | Newer units ship with the second chip; firmware that ignores it can't save |
| Installable and removable through the standard FM-1 update path, with its own FM-1_ identity | Hub requirement; users must be able to return to stock |

### 1.6 Open questions

| ID | Question | Answer |
|---|---|---|
| ~~Q-1~~ | ~~Primary user?~~ | Both the soloist practising alone and the soloist performing. Tabla learners aren't a target |
| ~~Q-2~~ | ~~MIDI sync core or add-on?~~ | Core (J-8) |
| ~~Q-3~~ | ~~Name?~~ | Riyaz |
| ~~Q-4~~ | ~~Screen reader from the start?~~ | No (becomes a non-goal in Section 2) |

</details>

---

## 2. Goals and requirements

Nine goals: ready in seconds; a 15-taal library with 5+ variations each, fills, tihais and humanised randomness; a taal display you can read at a glance; an editable sequencer (deferred); 10-360 matras per minute; two deeply tunable synthesised tanpuras; a deeply tunable shruti box; MIDI sync; and a joyous LOOM-8-style UI. No screen reader, melody instruments, other percussion or user samples for now.

<details><summary><b>✅ Agreed</b> · show section</summary>

Riyaz succeeds when a soloist can switch it on, have tabla, tanpura and shruti box playing in tune within seconds, keep their place in any common taal at any laya, and make the accompaniment their own: their thekas, their drone. It has to sound good enough to perform with and stay in time with other gear.

Priorities use MoSCoW: **Must**, **Should**, **Could**.

### G-1 Ready in seconds

Practice starts when the soloist sits down, not after setup.
*Serves: starting practice straight away.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-1 | At power-on Riyaz restores the last session: Sa, taal, variation, tempo, and which instruments were playing (stopped, ready to start) | Must | Power-cycle; every listed setting is as it was |
| FR-2 | One button starts and stops each of the three instruments (tabla, tanpura, shruti box) independently | Must | Each starts and stops alone, without affecting the others |
| FR-3 | One control sets Sa for all three instruments together, across at least G#2 to G#4 (male and female ranges), in semitone steps plus fine tuning in cents | Must | Changing Sa retunes all three; a tuner reads Sa within ±3 cents |
| QR-1 | Time from power-on to sound after pressing start | Should | 5 s or less |

### G-2 A complete, authentic taal library

The common taals are there, played the way tabla players play them.
*Serves: practising in a particular taal and laya; fills and variation changes on cue.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-4 | Built-in taals include at least: Teentaal, Ektaal, Jhaptaal, Rupak, Keherwa, Dadra, Deepchandi, Dhamar, Chautaal, Tilwada, Jhoomra, Addha, Sooltaal, Pancham Sawari, Bhajani | Must | Each is selectable and plays its correct number of matras and vibhags |
| FR-5 | Each taal has at least 5 variations: the basic theka and prakars (alternative thekas). A variation has laya versions (vilambit, madhya, drut) where tabla practice distinguishes them, chosen by the tempo (FR-52) | Must | At least 5 variations for every taal in FR-4 |
| FR-6 | Each variation has at least one fill (tukda or short phrase) and one tihai that lands on sam | Must | Every variation has both; triggering one plays it and the cycle resumes exactly at sam |
| FR-7 | A change of variation or a triggered fill takes effect at the next sam (or the next vibhag, as an option), never mid-stroke | Must | Measured on the audio output, the change starts on the beat |
| FR-50 | An intensity dial, 1 to 100, sets how many strokes fill each matra without changing the tempo: 50 plays the version as written; lower drops the least important strokes first, down to sam and one more stroke at 1; higher adds fillers (DhaGe, TiTa, TiRaKiTa), up to four strokes in every matra at 100. Sam, tali and khali strokes play at every setting | Must | At 1 only sam and one stroke sound; at 50 the output equals the written theka; at 100 every matra has four strokes; a turn is heard from the next matra |
| FR-51 | Tihai keys: while playing, white key 1 plays the variation's tihai, ending on the next sam it fits before; keys 2 to 8 raise intensity from the dial's value to 100 over that many cycles, counted from the next sam, and end the last cycle with the tihai on sam. Intensity then returns to the dial's value. The key lights count down; the last press wins; pressing the lit key cancels | Must | Key 4 pressed mid-cycle: the tihai's last bol lands on the sam that ends the fourth cycle after the next sam, measured on the output, and intensity is back at the dial's value after it |
| FR-52 | The tempo chooses a variation's laya version: the vilambit version below a slow threshold, the drut version above a fast one, madhya between (thresholds per taal, by default 60 and 200 matras per minute). The switch happens at sam, with 5 % hysteresis so a tempo near a threshold does not flip back and forth. A variation with fewer versions uses the nearest one | Must | Sweep the tempo from 40 to 220: the version changes near each threshold, only at sam; a variation with one version plays it at every tempo |
| FR-54 | Emphasis: strokes differ in loudness as a tabla player's do: sam strongest, a tali's start lifted, khali lighter, off-beats and quarter-beats softer, closed strokes lighter than open ones; a fill rises into sam and a tihai grows phrase by phrase to its landing. One EMPHASIS knob scales it from flat to strong | Must | At the default, Teentaal's sam is louder than a tali's start, which is louder than a beat; khali's Tin is about 8 dB under sam; at 0 every beat is equal |
| FR-34 | Randomness that keeps it alive: humanised timing and velocity (amount adjustable, 0 = machine-exact); alternate recordings of the same stroke so repeats never sound identical; and an optional auto mode that picks a variation or a fill now and then (how often adjustable) | Must | At 0 every pass is identical; above 0 passes differ audibly but stay on the beat; auto mode changes variation only at sam |
| QR-2 | Tabla timing jitter against the tempo grid | Must | 1 ms or less, measured on the output |
| QR-3 | Tabla sounds realistic enough for a soloist to perform with | Must | Owner's listening test against a live tabla recording |

### G-3 Never lose the cycle

At a glance, from a metre away, the soloist sees where they are in the taal.
*Serves: finding sam again.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-8 | The screen shows the whole cycle: every matra, sam marked X, tali by its number, khali as 0, and the matra now playing | Must | Correct for every built-in taal |
| FR-9 | The current bol is shown large, and animated graphics pulse with each stroke (bayan and dayan separately) | Must | Visible from 1 m in a normally lit room |
| FR-10 | While playing, the lights of white keys 9 to 16 follow the playhead (keys 1 to 8 are the tihai keys, FR-51) | Should | The lit key moves with each matra |
| QR-4 | Screen and LED updates track the audio | Should | Within 20 ms of the stroke |

### G-4 Make the theka your own

Any theka can be edited, and new taals added, on the device itself.

> [!NOTE]
> **Deferred** (owner, 2026-12-05): the editing design is to be worked through later. The requirements below are a placeholder and are not agreed. The rest of the design must still leave room for an editable sequencer.
*Serves: a theka that isn't built in, or a guru's own version.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-11 | The 16 white keys are sequencer steps; taals longer than 16 steps page through | Must | Every step of a 16-matra taal is on one page; Ektaal at 4 sub-steps uses three pages |
| FR-12 | The 11 black keys are a palette of bols: tapping one plays it; holding one and tapping white keys writes it onto those steps | Must | Writing Dha onto steps 1, 4 and 5 plays Dha there |
| FR-13 | A matra can be split into 1 to 8 sub-steps, so kayda-like phrases (TiRaKiTa, DhaTiDhaGe) can be written | Must | A matra split into 4 plays four strokes evenly |
| FR-14 | Each step has a bol (or a rest) and a velocity; changing either while playing is heard on the next pass | Must | Edit while playing; the change is heard next cycle |
| FR-15 | The user can make a new taal: number of matras (1 to 32), vibhags, and which vibhag is sam, tali or khali | Must | A new 9-matra taal plays and displays correctly |
| FR-16 | Edits can be saved to user slots, kept through power-off, and the built-in originals can always be restored | Must | Save, power-cycle, the edit is there; "restore" brings back the original |
| FR-17 | Copy and paste a matra or a vibhag | Should | Paste reproduces the copied steps |

### G-5 Steady, flexible laya

Tempo follows the music, from the slowest vilambit to the fastest drut.
*Serves: following the laya as it changes.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-18 | Tempo from 10 to 360 matras per minute, set with an encoder in steps of 1 (coarse steps with a button held); up to 720 is welcome but not required | Must | 10 and 360 play correctly |
| FR-19 | Changing tempo while playing is smooth: no restart, no skipped or doubled strokes | Must | Turn the encoder through the range while playing; no glitches |
| FR-20 | Tap tempo | Should | Four taps set the tempo within 2 % |
| FR-21 | Laya shortcuts: halve and double the tempo (thah, dugun) | Could | One press each |

### G-6 Two deeply tunable tanpuras

The tanpura is a full synthesised instrument with the controls a synth player expects, and there are two of them, so they can sit left and right as two real tanpuras do.
*Serves: a tanpura that suits the voice or raga.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-22 | Two tanpuras, each switched on or off, each with its own settings, level and pan, so they can be placed left and right; a slight detune and timing offset between them gives a real stereo width | Must | Both play together, panned apart; with one panned left and one right the drone is audibly wide |
| FR-53 | Link, on by default: while on, a change to either tanpura's strings or sound (pluck, jawari, tone, voicing) applies to both; on/off, level, pan, detune and pluck offset always stay per tanpura. Turning Link on copies the tanpura being edited onto the other | Must | With Link on, retuning string 1 on tanpura 1 retunes it on tanpura 2; pan stays different; with Link off, edits apply to one only |
| FR-23 | Strings: 4 per tanpura (5 or 6 as an option), each with its note relative to Sa (Pa, Ma, Ni, Sa, low Sa or any swara), fine tuning in cents (±50) and level | Must | Each string can be set; a tuner confirms each within ±3 cents |
| FR-24 | Pluck: cycle length (speed), string order, pause before the cycle repeats, and humanise (timing and strength); the two tanpuras can run in sync or offset | Must | Each parameter audibly changes the cycle |
| FR-35 | Exciter: pluck strength, pluck position on the string, finger noise | Must | Each audibly changes the attack |
| FR-36 | String: decay (sustain), damping (how fast the highs die), stiffness (inharmonicity) | Must | Each audibly changes the ring |
| FR-37 | Jawari: amount, sweep time (how long the buzz takes to settle), and brightness of the buzz | Must | The jawari can go from none to a strong open buzz |
| FR-38 | Body and filter: body resonance and size, and a tone filter (cutoff and resonance) | Must | Each audibly changes the tone |
| FR-39 | Movement: slow drift of pitch, brightness and level (an LFO or random walk, rate and depth), as the drone instruments on other FM-1 firmwares offer | Should | Audible slow movement at non-zero depth, none at 0 |
| FR-40 | Effects: reverb (size, decay, damping, mix) and chorus or width, shared by the drones | Must | Each audibly changes the space |
| FR-26 | Presets: factory characters (e.g. meditation, concert, bright, male, female) and user presets | Must | Recall a preset; save one, power-cycle, recall |
| QR-5 | The tanpura sounds like a real tanpura, with a living jawari, not an electronic drone | Must | Owner's listening test against CC0 tanpura recordings |

### G-7 A deeply tunable shruti box

The shruti box is a full synthesised instrument of its own, played alone or under the tanpuras, with the same family of synth controls.
*Serves: a steady reed drone that fits the raga.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-27 | Reeds across at least two octaves relative to Sa, each switched on or off independently (as the stops on a real shruti box), with fine tuning in cents, plus quick chords (Sa-Pa, Sa-Ma, Sa-Pa-Sa') | Must | Any combination sounds; a tuner confirms each within ±3 cents |
| FR-28 | Bellows: breathing depth and rate (push and pull), and attack and release when starting and stopping | Must | Each audibly changes the sound |
| FR-29 | Reed tone: brightness, nasal or soft character (reed shape), detune between reeds (beating), and level | Must | Each audibly changes the sound |
| FR-41 | Filter and movement: tone filter (cutoff and resonance) and slow drift, as for the tanpura | Should | Each audibly changes the sound |
| FR-30 | Presets: factory characters and user presets | Must | Recall a preset; save one, power-cycle, recall |
| QR-6 | The shruti box sounds like a reed instrument, not a synth pad | Must | Owner's listening test against a CC0 shruti box recording |

### G-8 Plays with other gear

Riyaz keeps time with a DAW or other instruments.
*Serves: playing with a DAW or other gear.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-31 | Sends MIDI clock, start and stop over USB (and Bluetooth) | Must | A DAW follows Riyaz's tempo and transport |
| FR-32 | Follows incoming MIDI clock, start and stop from USB, Bluetooth or the TRS jack | Must | Riyaz follows a DAW's tempo and transport |
| FR-33 | Sends each tabla stroke as a MIDI note, so a DAW can record or replace the sounds | Could | Notes arrive in the DAW with the right timing |
| QR-7 | Tempo drift against incoming MIDI clock | Must | No drift over 10 minutes |

### G-9 An easy, intuitive, joyous UI

Riyaz is a pleasure to use: you can find anything without the manual, the screen always tells you what the controls do, and it looks and feels alive. LOOM-8 (Charles Vestal) is the model.
*Serves: every job; starting practice straight away most of all.*

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| FR-42 | One consistent screen layout everywhere: a header (page, tempo, Sa, battery, unsaved mark), the page itself, and a strip naming the four knobs with their values and bars, plus a line saying what the encoders and keys do on this page | Must | Every page follows it |
| FR-43 | One shape for navigation: each instrument or function has a button; pressing it again goes to its next page; dots show which page you're on | Must | Every page is reachable in at most 3 presses from anywhere |
| FR-44 | Hold any button for a second to see a help card explaining it | Must | Every button has a card |
| FR-45 | Hold HOME and turn a knob to reset it to its default; values with a natural centre (pan, fine tune) stop there for a couple of clicks | Should | Works on every knob |
| FR-46 | Each instrument has its own colour, used on its pages, its graphics and its key lights | Must | Tabla, the two tanpuras and the shruti box are told apart by colour alone |
| FR-47 | Pictures that move with the sound: the taal chakra, tanpura strings that vibrate and buzz as they're plucked, shruti bellows that breathe, and parameter pictures that change as you turn the knobs | Must | Each picture visibly follows the sound and the knobs |
| FR-48 | Undo and redo for edits and settings, with a message saying what was undone | Should | Undo restores the previous value |
| FR-49 | Short messages confirm actions (saved, preset loaded, fill queued) without hiding the cycle | Must | Message shows, then the page returns |
| QR-12 | A new user can start a taal with tanpura at their Sa without the manual | Must | 3 of 3 first-time users manage it within 2 minutes |
| QR-13 | The screen redraws smoothly | Should | 30 frames per second or more during playback |

### 2.9 Baseline qualities

| ID | Requirement | Priority | Acceptance |
|---|---|---|---|
| QR-8 | All three instruments together never cause audio dropouts | Must | 10 minutes at 360 matras/min with all instruments on: no dropouts |
| QR-9 | Saves work on both FM-1 flash chips | Must | Save and reload on an old-chip and a new-chip unit |
| QR-10 | Installs from stock V15 and from another firmware, and the user can return to stock | Must | Firmware Hub test procedure passes |
| QR-11 | Every sound file's licence is known and declared | Must | fmhub.json `sounds` line, and a file listing each sample's source |

### 2.10 Non-goals

| ID | Non-goal | Why | Never / not now |
|---|---|---|---|
| NG-1 | Screen reader support | Owner's decision | Not now |
| NG-2 | Melody instruments (swarmandal, harmonium playing, lehra/nagma) | Riyaz accompanies a soloist; it doesn't play the melody | Not now (lehra could matter for tabla solo practice) |
| NG-3 | Other percussion (dholak, pakhawaj, drum kit) | Focus on tabla | Not now (a second sample set could add pakhawaj for Dhamar and Chautaal) |
| NG-4 | Loading your own samples onto the device | Needs a transfer tool and flash management | Not now |
| NG-5 | Recording audio on the device | Not needed; USB audio already records into a computer | Never |
| NG-6 | Improvised or generated tabla playing | Accompaniment should be predictable | Not now |
| NG-7 | Gharana playing styles (closed or open baaj) that change how a bol sounds | Needs a second set of recordings; variations already cover what is played | Not now (a style setting per variation, added in Section 3 Q-9) |

### 2.11 Open questions

| ID | Question | Answer |
|---|---|---|
| ~~Q-5~~ | ~~Taal list?~~ | FR-4 is the Must list; others (Brahmtaal, Matta, Jat, Khemta…) are Could |
| ~~Q-6~~ | ~~Tempo range?~~ | 10 to 360 matras per minute required; up to 720 welcome (FR-18) |
| ~~Q-7~~ | ~~Tabla follows Sa?~~ | Yes: the dayan retunes to Sa |
| ~~Q-8~~ | ~~Just intonation?~~ | Cents plus named shruti presets per swara |

</details>

---

## 3. Domain model

Two halves meet at Sa. Rhythm: taal → vibhag → matra; a variation is a theka (in up to three laya versions, chosen by tempo) plus fills and tihais written as bols on slots (1-8 per matra), thinned or filled by intensity; a bol always maps to the same strokes (one per drum), each with one or more recorded takes, which may glide (meend). Drone: two tanpuras (strings) and a shruti box (reeds), each note a swara relative to Sa, sound saved as a voicing. A session is what is live; setups are saved sessions.

<details><summary><b>✅ Agreed</b> · show section</summary>

Riyaz's world has two halves that meet only at **Sa**. The rhythm half is a taal: a cycle of matras grouped into vibhags, filled by a theka written in bols, and bols are played as strokes on the two drums. The drone half is instruments (two tanpuras and a shruti box) whose strings or reeds are swaras relative to Sa. A **session** holds the choices that are live right now.

In the diagram, **A → B means "A is made of B" or "A refers to B"**.

```mermaid
flowchart TD
  session["Session"] --> sa["Sa"]
  session --> laya["Laya"]
  session --> variation["Variation"]
  session --> intensity["Intensity"]
  session --> tanpura["Tanpura (x2)"]
  session --> shruti["Shruti box"]

  taal["Taal"] --> vibhag["Vibhag"]
  vibhag --> matra["Matra"]
  variation --> taal
  variation --> version["Laya version"]
  version --> theka["Theka"]
  variation --> phrase["Fill / Tihai"]
  theka --> slot["Slot"]
  phrase --> slot
  slot --> bol["Bol"]
  bol --> stroke["Stroke"]
  stroke --> take["Take (recording)"]

  tanpura --> string["String"]
  shruti --> reed["Reed"]
  string --> swara["Swara"]
  reed --> swara
  swara --> sa
  tanpura --> voicing["Voicing (preset)"]
  shruti --> voicing
```

### 3.1 The rhythm half

| Concept | Meaning | Example |
|---|---|---|
| **Taal** | A named rhythmic cycle: a number of matras grouped into vibhags. **Always:** at least one matra; exactly one sam, on the first matra; the vibhags add up to the matra count | Teentaal: 16 matras, vibhags 4+4+4+4 |
| **Vibhag** | A section of the taal, marked by a clap (tali, with its number), a wave (khali, 0), or sam (X, which is also the first tali). **Always:** the first vibhag starts on sam | Teentaal's third vibhag (matras 9-12) is khali |
| **Matra** | One beat of the taal. **Always:** belongs to exactly one vibhag | Teentaal matra 9, the first khali matra |
| **Laya** | The tempo, in matras per minute, and its family name: vilambit (slow), madhya (medium), drut (fast). It also chooses which laya version of the variation plays. **Always:** 10 to 360 matras per minute | Madhya laya, 160 |
| **Theka** | The basic accompaniment pattern for a whole cycle, written as bols on slots. **Always:** covers exactly one cycle | Teentaal: Dha Dhin Dhin Dha, Dha Dhin Dhin Dha, Dha Tin Tin Ta, Ta Dhin Dhin Dha |
| **Variation** | One way of playing a taal (the theka or a prakar): up to three laya versions, plus its own fills and tihais. **Always:** belongs to one taal; has at least one laya version, one fill and one tihai | Teentaal prakar 2, with madhya and drut versions, its own tukda and tihai |
| **Laya version** | A variation's theka as it is played at one laya; the tempo chooses which one plays. Vilambit versions have the most strokes per matra, since each matra is long; drut versions the fewest. **Always:** covers one cycle of the variation's taal; the version in play changes only at sam | Ektaal theka, vilambit version, with fillers inside each matra |
| **Intensity** | How many strokes fill each matra, 1 to 100, independent of tempo. 50 is the version as written; lower drops slots by rank; higher adds fillers. **Always:** sam, tali and khali strokes always play | Intensity 72: about half the matras doubled |
| **Filler** | Strokes added inside a matra when intensity is above 50, from a small table per bol. **Always:** the matra's written bol stays on the beat | Dha becomes Dha Ge, then Dha TiRaKiTa |
| **Slot** | A place for one bol (or a rest) in time: a matra divided into 1 to 8 equal parts. Carries a velocity and a rank: how important it is when intensity thins the theka (sam first, then vibhag starts, then the rest), worked out by the build | Matra 1 split in 4: Dha, Ti, Dha, Ge |
| **Bol** | A spoken tabla syllable, and what to play for it: one or two strokes (one per drum) played together. **Always:** at most one dayan and one bayan stroke; the same bol always maps to the same strokes | Dha = Na (dayan) + Ge (bayan); Tin = Tin (dayan) alone |
| **Stroke** | One hand action on one drum. Dayan (right, tuned to Sa): Na, Tin, Tun, Te, Re, Tas. Bayan (left, bass): Ge, Ghe, Ke, Kat. **Always:** belongs to one drum | Na: the ringing rim stroke on the dayan |
| **Take** | One recording of a stroke. A stroke has one or more takes, chosen in turn or at random, so repeats differ. A take may carry a pitch glide (meend), mostly for Ghe | Na, take 2 of 3; Ghe rising a whole tone over 200 ms |
| **Fill** | A short phrase (tukda, mukhda) that replaces part of the theka and ends exactly on the next sam. **Always:** ends on sam; shorter than or equal to one cycle unless stated | A 4-matra tukda ending on sam |
| **Tihai** | A phrase played three times, with equal gaps, so its last bol lands on sam. **Always:** three equal repeats; last bol on sam | (Dha Ti Dha Ge Na Dha –) x3, ending on sam |
| **Humanise** | How far timing and velocity may wander from the grid, and how often the auto mode may switch variation or play a fill. **Always:** 0 means machine-exact | Timing ±4 ms, velocity ±10 %, a fill every 4 cycles |

### 3.2 The drone half

| Concept | Meaning | Example |
|---|---|---|
| **Sa** | The tonic every pitch is measured from. Shared by all instruments, including the dayan. **Always:** one Sa per session | C# (MIDI 49) plus 12 cents |
| **Swara** | A note relative to Sa: one of the 12 (Sa, komal Re … Ni) in a given octave, with a fine offset in cents, either typed or from a named shruti | Komal Re in Todi: 90 cents above Sa (a named shruti) |
| **Tanpura** | A plucked drone instrument: strings plucked in a repeating cycle. Two exist in a session, each with its own level, pan and voicing; while linked, they share strings and voicing and differ only in on/off, level, pan, detune and pluck offset. **Always:** 4 to 6 strings | Tanpura 1, panned left: Pa Sa Sa low-Sa |
| **String** | One tanpura string: its swara, level, and its place in the pluck order | String 1: Pa below Sa, −2 cents |
| **Shruti box** | A reed drone: open reeds sound continuously, shaped by the breathing of the bellows | Sa and Pa reeds open, slow breathing |
| **Reed** | One reed: its swara and whether it is open | Reed Pa, open |
| **Voicing** | The sound of a drone instrument: every synth parameter (pluck, string, jawari, body, filter, movement), saved as a preset with a name. **Always:** belongs to one kind of instrument (tanpura or shruti box) | Tanpura voicing "Concert": bright jawari, 5 s cycle |
| **Setup** | A saved, named copy of a session, recalled in one action. **Always:** a fixed number of slots | Slot 3 "Yaman practice" |
| **Session** | Everything live now: Sa, laya, the chosen variation, intensity, humanise, which instruments are playing, and each instrument's voicing and strings or reeds. Restored at power-on | Sa C#, Teentaal prakar 2 at 160, both tanpuras on, shruti off |

### 3.3 Worked examples

Each example is written using only the concepts above.

**Example A: evening practice in Teentaal (the first use case).**

| Part | Value | Where it came from |
|---|---|---|
| Sa | C# (MIDI 49), 0 cents | The user's voice |
| Taal | Teentaal, 16 matras, vibhags 4+4+4+4: X, 2, 0, 3 | Standard |
| Variation | Theka; its madhya version plays, chosen by the tempo | Built-in |
| Intensity | 50: as written | Default |
| Theka slots | One slot per matra: Dha Dhin Dhin Dha / Dha Dhin Dhin Dha / Dha Tin Tin Ta / Ta Dhin Dhin Dha | Standard theka |
| Bols used | Dha = Na + Ge; Dhin = Tin + Ge; Tin = Tin; Ta = Na | Common mapping |
| Fill | Tukda over matras 13-16, four slots per matra (Dha Ti Dha Ge / Na Dha Ti Dha / Ge Na Dha Ti / Dha Ge Na –), resolving onto Dha at the next sam | Built-in (illustrative) |
| Tihai | The phrase "Dha Ti Dha Ge Na Dha" three times with equal rests between, placed so its last Dha lands on sam | Built-in (illustrative) |
| Laya | 160 matras per minute (madhya) | The user |
| Humanise | Timing ±3 ms, velocity ±8 %, auto off | Default |
| Tanpura 1 | Pa Sa Sa low-Sa, pan left 60 %, voicing "Concert" | Factory preset |
| Tanpura 2 | Pa Sa Sa low-Sa, pan right 60 %, +3 cents, cycle offset half a pluck, voicing "Concert" | Factory preset |
| Shruti box | Off | The user |

**Example B: Rupak with a Marwa drone (different on purpose: sam falls on khali, an odd matra count, and no Pa).**

| Part | Value | Where it came from |
|---|---|---|
| Sa | A (MIDI 57), −10 cents | A female voice, a harmonium tuned flat |
| Taal | Rupak, 7 matras, vibhags 3+2+2: X/0 (sam is khali), 1, 2 | Standard |
| Variation | Theka; its vilambit version plays, chosen by the tempo | Built-in |
| Intensity | 40: a little thinner than written | The user |
| Theka slots | Tin Tin Na / Dhi Na / Dhi Na | Standard theka |
| Bols used | Tin = Tin; Na = Na; Dhi = Tun + Ge (gharanas differ) | Common mapping |
| Fill | None chosen | |
| Tihai | A 2-cycle tihai ending on sam | Built-in |
| Laya | 60 matras per minute (vilambit) | The user |
| Humanise | Timing ±5 ms, velocity ±12 %, auto: a fill every 8 cycles | The user |
| Tanpura 1 | Ni Sa Sa low-Sa (Marwa has no Pa), pan left | The user |
| Tanpura 2 | Off | The user |
| Shruti box | Reeds Sa, Ni, high Sa open; slow breathing; voicing "Soft" | The user |

### 3.4 Gaps found by the examples

| Gap | Where it shows | What the model would need |
|---|---|---|
| Sam can also be khali (Rupak) | Example B | A vibhag can be both sam and khali; the display needs a mark for it |
| The same bol is played differently by different gharanas (Dhi, Dhin) | Example B | Either a fixed mapping, or a per-variation bol-to-stroke override (Q-9) |
| A tihai can span more than one cycle, or start mid-cycle | Example B | A phrase has a length in matras and is placed so its end lands on sam |
| Ghe is often played with a pitch glide (meend) on the bayan | Both | A stroke may carry a glide; samples would need pitch bending during playback (Q-11) |
| Bols that come as a group (TiRaKiTa, DhaGe, TiTa) | Example A | Either one slot per syllable (as written), or a "phrase bol" that fills sub-slots (Q-10) |
| A user may want to keep a whole setup ("Yaman practice") | Both | A saved session or setup, beyond the one live session (Q-12) |

### 3.5 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-9~~ | ~~Fixed bol mapping, or a gharana style per variation?~~ | | **Answer:** fixed for now. Gharana differences in *what* is played are just variations; a style setting (closed or open baaj) that changes how bols sound is NG-7, not now |
| ~~Q-10~~ | ~~Grouped bols: one per slot or as a unit?~~ | | **Answer:** one syllable per slot in the data; the palette may offer groups as shortcuts later, with the editor |
| ~~Q-11~~ | ~~Ghe with meend?~~ | | **Answer:** yes; a take may carry a pitch glide, played by bending the sample's playback rate |
| ~~Q-12~~ | ~~Saved named setups?~~ | | **Answer:** yes, a few slots (e.g. 16 on the white keys) |

---

</details>

---

## 4. Architecture

An fm1-base app with two rates: sound (sequencer included) in the audio render, UI in the frame; they share only params and one-way event queues. Sound modules never touch the platform. Three repeated shapes: Param, Instrument, Page. Taals in Bhatkhande text (D-2), two cores with a reduced mode (D-3), tabla bank in the resource region (D-4).

<details><summary><b>✅ Agreed</b> · show section</summary>

Riyaz is an fm1-base app: the platform owns the hardware and calls the app at two rates, **the audio render** (every 256 frames, about 5.8 ms, in an interrupt) and **the frame** (about 60 times a second, in the main loop). Everything that makes sound, including the sequencer, runs in the render so timing is sample-accurate; everything the player sees and touches runs in the frame. The two sides talk only through **parameters** (the frame writes, the render reads) and **events** (one-way queues, each with a single writer). Every adjustable value in Riyaz is one **Param** in one registry, so presets, setups, undo, reset, help and MIDI all work the same way for every knob.

### 4.1 System context

```mermaid
flowchart LR
  player([Soloist]) -- "keys, buttons, encoders, MASTER" --> riyaz[Riyaz on the FM-1]
  riyaz -- "screen, LEDs" --> player
  riyaz -- "audio: speaker, headphones, USB audio" --> ears([Listener / recorder])
  daw([DAW or other gear]) <-- "MIDI clock, start, stop (USB, Bluetooth); in also on TRS" --> riyaz
  installer([Installer page or hub flasher]) -- "firmware package: app + tabla sample bank" --> riyaz
```

### 4.2 Modules and dependency rules

An arrow means "depends on". Platform calls come in only through `app` (the glue), `ui` and `store`; the sound modules never touch the platform, so they run unchanged in the host simulator, the browser emulator and unit tests.

```mermaid
flowchart TD
  app["app (glue: the fm1-base contract)"] --> ui
  app --> engine
  app --> store
  app --> midi
  ui --> session
  ui --> params
  ui --> library
  store --> session
  midi --> transport
  engine["engine (render graph, both cores)"] --> transport
  engine --> sequencer
  engine --> tabla
  engine --> tanpura
  engine --> shruti
  engine --> fx
  sequencer --> library
  sequencer --> transport
  tabla --> bank
  tabla --> tuning
  tanpura --> tuning
  shruti --> tuning
  tabla --> dsp
  tanpura --> dsp
  shruti --> dsp
  fx --> dsp
  session --> params
  session --> library
  tabla --> params
  tanpura --> params
  shruti --> params
  sequencer --> params
```

| Module | Responsibility (one sentence) | May depend on | Must not depend on |
|---|---|---|---|
| `app` | Implements fm1-base's contract (init, render, frame, panic, files) and wires the modules together | everything below | nothing depends on it |
| `ui` | Turns keys, buttons and encoders into param changes and events, and draws pages and pictures | session, params, library, platform drawing | the sound modules' internals |
| `store` | Saves and loads the session, setups and presets in flash, versioned, on both flash chips | session, platform storage | sound modules |
| `midi` | Reads and sends MIDI clock, start, stop and stroke notes | transport, platform MIDI | ui |
| `session` | Holds the live choices (Sa, taal, variation, laya, instruments on, voicings) as params, and setups as saved copies | params, library | platform |
| `params` | The registry: every adjustable value's id, name, range, default, curve, display format and help text; the shared snapshot the render reads | nothing | everything else |
| `library` | The built-in taals, variations, fills, tihais and the bol-to-stroke table, as read-only data generated at build time | nothing | everything else |
| `transport` | Musical time: tempo, position in the cycle (matra and slot), start and stop, following or leading MIDI clock | nothing | platform |
| `sequencer` | Walks the variation in time and emits stroke events at sample offsets; queues variation changes, fills and tihais for the next sam; applies humanise and auto mode | library, transport, params | tabla internals, platform |
| `tabla` | Plays stroke events from the sample bank: voices, takes, retuning to Sa, meend, choke | bank, tuning, dsp, params | sequencer, platform |
| `bank` | Reads the tabla sample bank from the flash resource region: index, takes, decoding | nothing (a byte pointer is passed in) | platform |
| `tanpura` | One synthesised tanpura (two instances): strings, pluck cycle, exciter, string, jawari, body, filter, movement | tuning, dsp, params | other instruments, platform |
| `shruti` | The synthesised shruti box: reeds, bellows, reed tone, filter, movement | tuning, dsp, params | other instruments, platform |
| `fx` | Shared reverb and chorus sends, and the final mix with pans and levels | dsp | instruments |
| `tuning` | Sa, swaras, cents and named shrutis to frequency | nothing | everything else |
| `dsp` | Small building blocks: oscillators, filters, delay lines, noise, smoothing, ADPCM decode | nothing | everything else |
| `engine` | Runs the render graph each block: sequencer, then instruments, then fx, split across the two cores | the sound modules, transport | ui, store |

**Rules that hold everywhere:**
- Dependencies point down the diagram only; there are no cycles.
- The render never allocates, never waits on a lock, never touches flash writes, and never calls the UI.
- Shared state has one writer: params and events are written by the frame side and read by the render, except transport position and meters, written by the render and read by the frame.

### 4.3 The three repeated shapes

The design is built from three shapes, used everywhere:

| Shape | What it is | Where it repeats |
|---|---|---|
| **Param** | An id with a name, range, default, curve, format and help text | Every knob on every page; presets and setups are lists of param values; undo, reset (HOME + knob), MIDI CC, and the help cards all work on params |
| **Instrument** | `init`, `set` (from params), `trigger` (an event), `render` (add into a stereo buffer) | Tabla, tanpura (x2), shruti box; a future pakhawaj or swarmandal plugs in the same way |
| **Page** | A title, a colour, four knob params, what the encoders and keys do, and a picture to draw | Every screen; navigation (button, press again for the next page) is the same for all |

Inputs mirror outputs: a stroke can come from the sequencer, from a black key, or from MIDI in, and goes out to the tabla and, optionally, to MIDI out; the same event type serves all four.

### 4.4 Extension points

| Extension | How it's added | Contract |
|---|---|---|
| A new taal or variation | Write it in Bhatkhande plain text (D-2); the build compiles it into tables | Must declare matras, vibhags and marks; every variation has at least one fill and one tihai ending on sam (the build checks) |
| New tabla recordings | Add files and a manifest line; the build packs the sample bank | Each file names its stroke and take, licence and source (QR-11); bank size within the flash budget |
| A new instrument | Implement the Instrument shape and register its params and pages | No platform calls; renders within its CPU budget |
| A new page | Add a Page entry | Uses only registered params |
| The sequence editor (G-4, deferred) | A set of pages that write user variations into the session; the sequencer reads user and built-in variations the same way | User variations use the same data shape as the library's |
| A gharana style (NG-7) | A second bol-to-stroke table chosen per variation | Same bols, different stroke ids |

### 4.5 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-13~~ | ~~If the second core can't start?~~ | | **Answer:** keep running with less (one tanpura, smaller reverb) and say so on screen; designed for two cores (D-3) |
| ~~Q-14~~ | ~~Where do the tabla samples live?~~ | | **Answer:** fm1-base's resource region, carried in the package and written by the update loader (D-4) |
| ~~Q-15~~ | ~~How should the built-in taals be written?~~ | | **Answer:** Bhatkhande plain text, as Tabla Focus, Taal Studio and Taalika write it (no machine-readable standard exists): space between matras, `\|` between vibhags, marks `X 2 0 3`, `/` between bols sharing a matra, `-` silence, `S` hold, plus a header line per taal and variation. Recorded as D-2 |

---

</details>

---

## 5. Module design

C interfaces for each module: params registry (one writer, lock-free reads), library compiled from Bhatkhande text with build-time checks, transport, sequencer (changes land on sam, seeded humanise), sample bank and 12-voice tabla, two tanpuras and shruti box, fx, engine (fixed block order over two cores), session, store (auto-save when stopped), midi and ui. While playing, no control triggers a single stroke; when stopped, all 27 keys are the bol palette.

<details><summary><b>✅ Agreed</b> · show section</summary>

Interfaces are C (the firmware's language), signatures and types only. Every sound module takes its inputs as arguments and its settings from `params`, so each can be unit-tested on a Mac with no platform. Time inside the render is counted in **frames** (samples at 44.1 kHz) from the start of the block.

### 5.1 `params`

- **Responsibility:** the one registry of every adjustable value, and the live values the render reads.
- **Public interface:**

  ```c
  typedef enum { P_SA, P_SA_CENTS, P_TEMPO, P_HUMAN_TIME, P_HUMAN_VEL, P_AUTO_EVERY,
                 P_TABLA_LEVEL, /* ... */ P_TP1_FIRST, P_TP1_CYCLE, P_TP1_JAWARI, /* ... */
                 P_TP2_FIRST, /* tanpura 2: same block, same order */ P_SH_BREATH, /* ... */ P_COUNT } param_id;
  typedef struct {
      const char *name;        /* "JAWARI": the knob strip's label */
      float min, max, def;     /* in the display unit */
      uint8_t curve;           /* LIN, EXP, STEP (named choices) */
      uint8_t detent_mid;      /* stops at the centre (pan, cents) */
      const char *const *choices;   /* for STEP: "PA", "MA", "NI" ... */
      const char *unit, *help; /* "s", one-line help for the card */
  } param_def;

  const param_def *param_def_of(param_id);
  float param_get(param_id);              /* any side */
  void  param_set(param_id, float v);     /* frame side only: clamps, marks dirty, records undo */
  void  param_reset(param_id);            /* to def */
  int   param_text(param_id, char *out);  /* the value as shown: "4.5 s", "PA" */
  ```

- **Owns state:** `float live[P_COUNT]`.
- **Invariants:** `min <= live[i] <= max` always; only the frame side writes; a 32-bit float write is atomic on the chip, so the render reads without locks. Tanpura 1 and 2 have identical parameter blocks at a fixed offset (`P_TP2_x = P_TP1_x + TP_BLOCK`). While `P_TP_LINK` is on, `params_set` on a shared tanpura parameter also writes the same offset in the other block; the per-tanpura ones (on/off, level, pan, detune, pluck offset) are marked in the registry and never mirrored.
- **Errors and edge cases:** out-of-range sets are clamped, never rejected; loading a preset with unknown ids skips them.

### 5.2 `library`

- **Responsibility:** read-only taal data, compiled at build time from Bhatkhande text (D-2).
- **Public interface:**

  ```c
  enum { MARK_SAM, MARK_TALI, MARK_KHALI, MARK_SAM_KHALI };
  typedef struct { uint8_t bol; uint8_t vel; } slot;          /* bol 0 = silence, 1 = hold (S) */
  typedef struct { uint16_t matras; const uint8_t *div;        /* slots in each matra, 1..8 */
                   const slot *slots; } pattern;                /* slots in order */
  typedef struct { pattern theka; const uint8_t *rank; } version;   /* rank per slot, 255 = sam */
  typedef struct { const char *name;
                   version laya[3];                             /* VILAMBIT, MADHYA, DRUT; matras 0 = none */
                   uint8_t nfill, ntihai;
                   const pattern *fills, *tihais; } variation;  /* fills/tihais end on sam */
  typedef struct { const char *name; uint8_t matras, nvibhag;
                   const uint8_t *vibhag_len, *vibhag_mark, *tali_no;
                   uint16_t vilambit_below, drut_above;         /* matras per minute; FR-52 */
                   uint8_t nvar; const variation *vars; } taal;
  /* intensity above 50: what a matra holding this bol becomes, split 2, 3 or 4 ways */
  typedef struct { uint8_t bol; const uint8_t *in2, *in3, *in4; } filler;
  extern const filler FILLERS[]; extern const uint8_t NFILLERS;
  typedef struct { const char *name; int8_t dayan, bayan; } bol;  /* stroke ids, -1 none */

  extern const taal TAALS[]; extern const uint8_t NTAALS;
  extern const bol BOLS[];   extern const uint8_t NBOLS;
  /* the palette when stopped (Q-20): key 0..26 -> a bol, or a group of bols played at the tempo */
  typedef struct { uint8_t n; const uint8_t *bols; } palette_entry;
  const palette_entry *palette_key(uint8_t key);   /* black keys: core 11; white keys: the rest and groups */
  ```

- **Invariants (checked by the build):** vibhag lengths sum to `matras`; the first vibhag is sam; every version's theka covers one cycle; every variation has at least one version, one fill and one tihai; sam's slot has the highest rank and every vibhag's first slot outranks the rest of its vibhag; every bol in a theka has a filler; every fill and tihai is at most a whole number of cycles long and ends on sam; every bol name in the text exists in `BOLS`.
- **Errors and edge cases:** the build fails with the file and line of any broken rule; nothing is checked at run time.

### 5.3 `transport`

- **Responsibility:** musical time: tempo, position in the cycle, start and stop, leading or following MIDI clock.
- **Public interface:**

  ```c
  typedef struct { uint16_t matra; float frac; uint32_t cycle; } tpos;   /* matra 0 = sam */
  void transport_set_tempo(float matras_per_min);
  void transport_start(void); void transport_stop(void);
  void transport_follow(int on);                     /* follow MIDI clock */
  void transport_clock_in(uint32_t t24);             /* a 24 ppq tick (platform time) */
  /* render: advance one block; calls on_tick for each matra or 1/24 matra boundary crossed,
     with the frame offset in the block */
  void transport_advance(uint32_t nframes, uint16_t matras_in_cycle,
                         void (*on_tick)(uint32_t offset, tpos at, int is_matra));
  tpos transport_pos(void);                          /* the frame side reads it for drawing */
  ```

- **Owns state:** phase (double, in matras), tempo, playing flag, clock-follow filter.
- **Invariants:** position is monotonic while playing; a tempo change keeps the phase continuous (no jump); stop then start begins at sam.
- **Errors and edge cases:** a clock that stops for over 0.5 s while following counts as stop; tempo is clamped to 10-360 (720 if allowed).

### 5.4 `sequencer`

- **Responsibility:** walks the current variation in time and emits stroke events; picks the laya version for the tempo; thins or fills it for intensity; queues changes for sam; tihai keys and their build-up; humanise and auto mode.
- **Public interface:**

  ```c
  typedef struct { uint32_t offset; int8_t stroke; uint8_t vel; int8_t take; } stroke_ev;
  void seq_select(const taal *t, uint8_t var);       /* applied at the next sam if playing */
  void seq_queue(uint8_t kind, uint8_t index);       /* FILL: next cycle that fits, ending on sam */
  void seq_intensity(uint8_t v);                     /* 1..100, heard from the next matra */
  void seq_tihai_in(uint8_t cycles);                 /* 1: tihai at the next sam it fits; 2..8: build-up
                                                        over that many cycles from the next sam; 0: cancel */
  int  seq_tihai_left(void);                         /* cycles to go, for the key lights; -1 if none */
  void seq_seed(uint32_t seed);                      /* humanise is deterministic for a seed (tests) */
  /* render: the events falling in this block, in time order; returns how many */
  uint32_t seq_block(uint32_t nframes, stroke_ev *out, uint32_t max);
  int seq_now(uint16_t *matra, uint8_t *slot, uint8_t *bol);   /* for the display */
  ```

- **Owns state:** current pattern, version and read position, the queued change, the dial's intensity and the build-up (start cycle, length, intensity in effect), PRNG state, auto-mode counter.
- **Invariants:** a queued variation, fill or tihai starts so that it ends exactly on sam (or begins exactly at sam, for a variation); humanised timing never moves a stroke across sam or before the previous stroke; at humanise 0 the output is identical every cycle; at intensity 50 the output is the written version; no intensity removes a sam, tali or khali stroke; the version and a build-up's start change only at sam; after a tihai lands, intensity is the dial's value.
- **Errors and edge cases:** a fill longer than the remaining cycle waits for the next one; selecting another taal while playing switches at sam and restarts from its matra 1; a hold (S) emits nothing and does not choke the ringing stroke.

### 5.5 `bank` and `tabla`

- **Responsibility:** `bank` reads the sample bank from the resource region; `tabla` plays stroke events as voices.
- **Public interface:**

  ```c
  /* bank */
  typedef struct { const uint8_t *data; uint32_t frames; uint32_t rate; float root_hz;
                   float glide_cents, glide_ms; uint8_t drum; } take_info;
  int  bank_open(const uint8_t *res, uint32_t len);  /* 0 ok; checks magic, version, CRC */
  int  bank_takes(int8_t stroke);                    /* how many takes */
  const take_info *bank_take(int8_t stroke, uint8_t i);

  /* tabla: the Instrument shape */
  void tabla_init(void);
  void tabla_trigger(const stroke_ev *e);            /* render side */
  void tabla_render(float *l, float *r, uint32_t n); /* adds into the buffers */
  ```

- **Owns state:** 12 voices (decoder state, position, rate, gain, drum); the take rotation per stroke.
- **Invariants:** dayan takes are pitched so the dayan's fundamental is Sa (or Sa's octave nearest the recording); bayan takes are not retuned except by meend; a new stroke on a drum chokes that drum's ringing strokes when the stroke is a closed one (Ke, Kat, Te, Tas), with a 3 ms fade, never a click; voice stealing takes the oldest, quietest voice.
- **Errors and edge cases:** with no valid bank, `tabla_trigger` does nothing and `bank_open` reports why (the UI shows it); retuning beyond ±7 semitones from the recording uses the take's nearest octave.

### 5.6 `tanpura` and `shruti`

- **Responsibility:** the two synthesised drones (Instrument shape); a tanpura instance is selected by its parameter block.
- **Public interface:**

  ```c
  typedef struct tanpura tanpura;                     /* opaque, in the RAM pool */
  void tanpura_init(tanpura *t, param_id block, uint32_t seed);
  void tanpura_on(tanpura *t, int on);                /* fades in from its next pluck / fades out */
  void tanpura_render(tanpura *t, float *l, float *r, uint32_t n);

  typedef struct shruti shruti;
  void shruti_init(shruti *s);
  void shruti_on(shruti *s, int on);                  /* bellows attack / release */
  void shruti_render(shruti *s, float *l, float *r, uint32_t n);
  ```

- **Owns state:** strings (delay lines or oscillators, exciter, jawari and filter state), the pluck clock; reeds and bellows phase.
- **Invariants:** reads its params once per block and smooths every change (no zipper noise, no clicks); tuning follows Sa within one block; output stays finite and below full scale for any parameter combination.
- **Errors and edge cases:** a string set to the same note as another is allowed; turning off fades out over the release time.

### 5.7 `fx`, `tuning`, `dsp`

- **`fx`:** `fx_render(const float *dry_l, const float *dry_r, const float *send_l, const float *send_r, int32_t *out, uint32_t n, float master)`: reverb and chorus on the send, mix, soft limit, convert to the platform's 24-bit stereo. Invariant: output never clips hard. A smaller reverb is used in the one-core mode (D-3).
- **`tuning`:** `float swara_hz(float sa_hz, int8_t semis, float cents)`; `float sa_hz(void)`; named shrutis as a table of cents per swara. Pure functions.
- **`dsp`:** oscillators, one-pole and state-variable filters, fractional delay lines, noise, parameter smoothing, IMA ADPCM decode. Pure, no global state.

### 5.8 `engine`

- **Responsibility:** runs one render block: events in, sequencer, instruments, fx, across two cores.
- **Public interface:** `void engine_init(int two_cores); void engine_render(int32_t *lr, uint32_t n, uint32_t master_q12); void engine_panic(void);`
- **Invariants:** order per block is (1) drain frame-to-render events, (2) MIDI in, (3) transport and sequencer, (4) the second core renders tanpuras and shruti into its own buffers while the first renders tabla, (5) wait, (6) fx and mix, (7) publish position and meters. No allocation; nothing waits except step 5.
- **Errors and edge cases:** if the second core misses its job, the first does it (fm1-base's fallback) and the reduced mode starts at the next block.

### 5.9 `session`, `store`, `midi`, `ui`

- **`session`:** `session_apply(void)` pushes the live choices into the modules; `session_capture(setup *out)` and `session_recall(const setup *in)` copy all params plus the taal and variation. Owns the current taal and variation indices; params hold the rest.
- **`store`:** `store_save(kind, slot)`, `store_load(kind, slot)`, `store_autosave_tick(void)` for kinds SESSION, SETUP (16), TANPURA_PRESET (16), SHRUTI_PRESET (16). Each record is `{magic, version, length, crc, param id/value pairs}`, so a newer firmware reads an older record by id. Writes happen only from the frame side, and the session is auto-saved only when stopped (flash writes pause the sound).
- **`midi`:** `midi_in_render(void)` (clock, start and stop; incoming notes do not trigger strokes, matching Q-18) and `midi_out_tick(...)` (clock, start, stop, optional stroke notes); called from the engine.
- **`ui`:** `ui_frame(void)`: reads input, applies it as `param_set` or events, draws the current Page. While playing, no control triggers an individual stroke (Q-18): input only changes behaviour. A Page is `{title, colour, param_id knob[4], hints, draw(picture)}`. Owns page, page index, held-button state, help card, messages and the undo stack.

### 5.10 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-16~~ | ~~Saving: automatic or with SAVE?~~ | | **Answer:** auto-save the session when stopped; SAVE for presets and setups |
| ~~Q-17~~ | ~~Tabla voices?~~ | | **Answer:** 12 |
| ~~Q-18~~ | ~~Live black-key strokes over the theka?~~ | | **Answer:** no. While playing, buttons, keys and knobs change behaviour (variation, fills, tempo, sound) but never trigger individual strokes |
| ~~Q-19~~ | ~~What do the black keys do while playing, and when stopped?~~ | | **Answer:** while playing, live controls (variations, fill, tihai, auto, halve, double; changes land on sam); when stopped, they audition bols. White keys, for now: a playhead display only (the lit key follows the matra); more jobs may come once the UI is designed |
| ~~Q-20~~ | ~~White keys extend the bol palette when stopped?~~ | | **Answer:** yes. When stopped: black keys are the core 11 bols (Dha, Dhin, Dhi, Ta, Tin, Tun, Ge, Ghe, Ke, Ti, Re); white keys are the remaining bols and common groups (TiRaKiTa, DhaGe, TiTa…), groups auditioned at the current tempo. Exact list fixed when the library is written |

---

</details>

---

## 6. Key flows

Power-on restores everything stopped. Start begins on sam; one stop press ends on a Dha at sam, two stop at once. Variations start at sam, fills and tihais end on sam (last press wins). Tempo changes keep the phase continuous. MIDI follow at 24 clocks per matra by default (setting). Drone changes glide. Auto-save only after 2 s of complete silence. Second-core failure drops to reduced mode.

<details><summary><b>✅ Agreed</b> · show section</summary>

Seven flows matter. Two rules hold in all of them: **the frame side never makes sound** (it only sets params or posts events), and **the render side never waits** (it reads what is there at the start of each block).

### 6.1 Power-on

```mermaid
sequenceDiagram
  participant P as fm1-base
  participant A as app
  participant S as store
  participant B as bank
  participant E as engine
  P->>A: app_init()
  A->>S: load SESSION (or defaults)
  A->>B: bank_open(plat_res())
  B-->>A: ok, or a reason (missing, torn, old)
  A->>P: plat_cpu2_set(1)
  P-->>A: 0 (two cores) or -1 (reduced mode, D-3)
  A->>E: engine_init(two_cores)
  P->>A: app_ui_init()
  A-->>A: first page: the taal chakra, everything stopped
```

- Everything comes back as it was, but **stopped** (FR-1); nothing sounds until a start button is pressed.
- A missing bank or a reduced mode is said once on screen, then shown as a small mark in the header.

### 6.2 Tabla transport

```mermaid
stateDiagram-v2
  [*] --> Stopped
  Stopped --> Playing: start (begins on sam)
  Playing --> Stopping: stop
  Stopping --> Stopped: plays on to sam, ends with Dha there (Q-21)
  Playing --> Stopped: stop pressed twice
  Stopped --> Following: MIDI Start received while following
  Following --> Stopped: MIDI Stop, or clock lost for 0.5 s
  Playing --> Playing: tempo, intensity, variation, fill, tihai keys (land on sam)
```

- Start always begins at sam with the first slot of the theka, on the first frame of the next block (at most 5.8 ms later).
- The drones are independent of this machine: each has only on and off (6.6).

### 6.3 A tihai key: build-up landing on sam

```mermaid
sequenceDiagram
  participant U as ui (frame)
  participant Q as event queue
  participant Sq as sequencer (render)
  participant T as tabla
  U->>Q: TIHAI_IN {3} (white key 3)
  U-->>U: message "TIHAI IN 3", white keys 1-3 lit
  Q->>Sq: drained at the next block
  Sq-->>Sq: build-up starts at the next sam; tihai start = end of the third cycle - tihai length
  loop each matra of the three cycles
    Sq-->>Sq: intensity in effect rises from the dial's value toward 100
    Sq->>T: stroke events from the version, thinned or filled for that intensity
  end
  Sq->>T: the tihai, from its start
  Sq-->>U: one key light goes out at each sam
  Sq-->>Sq: last bol lands on sam; intensity back to the dial's value
```

- Key 1 has no build-up: the tihai starts at end of cycle - tihai length, or in the next cycle if that is already past.
- A variation change takes effect **at** sam; a fill or tihai **ends** on sam. A second request before the first lands replaces it (the last press wins), and pressing the same key again cancels it.
- Auto mode posts the same events itself, at most once per its period.

### 6.4 Tempo change while playing

- The knob writes `P_TEMPO`; the render reads it at the start of each block and changes the rate at which the transport phase advances. The phase itself never jumps, so no stroke is skipped or doubled (FR-19).
- Strokes already sounding keep their pitch and length; only the spacing of future strokes changes.
- Halve and double (black keys while playing) change tempo at the next sam, not mid-cycle, and the theka continues at the same matra.
- When the tempo crosses a laya threshold, the variation's version for the new laya takes over at the next sam (FR-52).
- Intensity (ALGO on Home) works the same way as tempo: the render reads it each block and applies it from the next matra.

### 6.5 Following MIDI clock

- With follow on, a MIDI Start makes the tabla start at sam on the next clock tick; Stop stops it; Continue resumes from the current position.
- By default 24 clocks are one matra (a quarter note); a setting makes a matra an eighth or a half note (Q-23). The transport's tempo is a smoothed estimate from the tick times (plat_midi_in_t24), and its phase is pulled toward the ticks so it never drifts (QR-7).
- The tempo knob is greyed while following, and the header shows "EXT".
- When Riyaz leads, it sends Start at sam, 24 clocks per matra, and Stop; the clock keeps running while stopped so a DAW can stay locked.

### 6.6 A drone knob, and a drone on and off

```mermaid
sequenceDiagram
  participant U as ui (frame)
  participant Pm as params
  participant Tp as tanpura 1 (render, core 2)
  U->>Pm: param_set(P_TP1_JAWARI, 0.62)
  U-->>U: knob strip and string picture update
  Tp->>Pm: reads its block at the next block start
  Tp-->>Tp: glides the value over ~20 ms
```

- Turning a tanpura on starts its pluck cycle at its first string on the next block; turning it off lets the ringing strings decay over the release time (no cut).
- The shruti box on and off follows the bellows attack and release.
- Changing Sa retunes the drones by gliding over 50 ms (a quick slide, never a jump); the dayan follows Sa at its next stroke.

### 6.7 Auto-save

- Any param or session change marks the session dirty. The frame side saves it only when **everything is silent** (tabla stopped, both tanpuras and the shruti box off) for 2 s (Q-22). While a drone plays, the session stays dirty and the header shows the unsaved mark; nothing is lost unless the power goes before the next silence.
- SAVE (pressed) stores a preset or a setup explicitly, with a message.
- A save never runs in the render, and the store writes one record at a time, checked by CRC on the next load; a torn write leaves the previous record in use.

### 6.8 The second core fails

- If the second core misses a job, the first does it at once (fm1-base's fallback) so that block still sounds. From the next block the engine is in reduced mode: tanpura 2 fades out, the small reverb replaces the large one, and the header shows a mark. It stays so until power-off.

### 6.9 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-21~~ | ~~How should stop sound?~~ | | **Answer:** one press plays on to sam and ends with a Dha there; a second press stops at once |
| ~~Q-22~~ | ~~When should the session auto-save?~~ | | **Answer:** only when everything is silent (tabla stopped and both drones off), after 2 s of silence; never while anything sounds |
| ~~Q-23~~ | ~~MIDI clocks per matra?~~ | | **Answer:** a setting (matra = quarter, eighth or half note), default quarter |

---

</details>

---

## 7. User interface

Wireframes on a [design canvas](https://claude.ai/artifact/LUBXBzng6rEU4iCh7vPvUo), drawn on the FM-1's own fonts (12 px minimum). Four bands on every page; one button per instrument (ENV and LFO for the tanpuras, with Link on by default); one Home with the taal chakra, where SELECT sets tempo and ALGO intensity; white keys 1-8 land a tihai on sam after a build-up of up to eight cycles; the tempo picks the laya version.

<details><summary><b>✅ Agreed</b> · show section</summary>

The UI is drawn as wireframes on a design canvas: **[Riyaz FM-1 UI wireframes](https://claude.ai/artifact/LUBXBzng6rEU4iCh7vPvUo)** (private to the owner). It shows a controls map and eight screens at 2x the FM-1's 240 x 240. This section records what the wireframes decide; the canvas is the picture of it. It serves G-9 (a joyous UI) and the display requirements of G-3.

### 7.1 One screen layout everywhere

Every page uses the same four bands, as LOOM-8 does (FR-42):

| Band | Height (px) | Holds |
|---|---|---|
| Header | 24 | Page name in the instrument's colour; tempo, Sa; one chip per instrument (filled = playing, outline = off); preset name with a star when changed |
| Page | about 156 | The page's picture: chakra, drums, strings, harmonics, bellows and reeds, or big numbers. Status such as the variation or what is queued sits inside it |
| Knob strip | 38 | The four knobs: label, value, a bar in the instrument's colour |
| Footer | 18 | What the encoders and keys do on this page, and dots for the page within its button |

Text uses only fm1-base's Barlow font set, and nothing is smaller than 12 px:

| Font | Size (px) | Used for |
|---|---|---|
| L | 31 bold | Big readouts: the bol, Sa, tempo |
| M | 23 | A large value, when a page needs one |
| B | 15 bold | Header titles, knob values, string names |
| S | 15 | Sentences: help cards |
| XS | 12 | The minimum: knob labels, lists, captions, footer |

The first wireframes used 8.5-10 px text and a separate tag line; they were replaced by this set.

Colours: tabla saffron, tanpura 1 teal, tanpura 2 blue, shruti box pink, PLAY green, red kept for warnings. Sam, tali and khali always also carry X, a number or 0, never colour alone.

### 7.2 What every control does

| Control | Does |
|---|---|
| HOME | Home: the taal chakra and the four levels, playing or stopped. Held: shift (HOME + knob resets it) |
| SEQ | Taal and variation; again: humanise and auto mode |
| ENV / LFO | Tanpura 1 / tanpura 2: strings, pluck, jawari and tone, space. Link (on by default, on the space page) makes strings and sound edits apply to both |
| EDIT | Shruti box: reeds and bellows; again: reed character and fine tuning |
| FX | Space: reverb and width |
| GLO | Global: Sa and laya; again: MIDI; again: setups and settings |
| PLAY | Start or stop the page's instrument (tabla on Home and Taal). While the tabla plays: one press ends on sam, two stop at once. Held: start or stop everything |
| REC | Tap tempo |
| ARP | Auto mode on or off |
| SAVE | Save a preset; held + white key: save a setup |
| SEL | Open or confirm in lists; flips the knob strip to a page's second set of knobs; held + knob: fine steps |
| OCT− / OCT+ | Sa down or up a semitone, from any page |
| SELECT | Tempo, from any page |
| ALGO | Intensity on Home (Section 7.4); variation on the Taal page; the string or reed being edited on drone pages |
| PRESET | Taal on taal pages; preset on drone pages |
| K1-K4 | The knob strip |
| MASTER | Volume |
| Black keys, playing | VAR 1-5, FILL, AUTO, half tempo, double tempo, CANCEL (all land on sam); one spare |
| White keys, playing | Key 1: tihai on the next sam. Keys 2-8: build up over 2-8 cycles and land a tihai on sam (Section 7.4). Keys 9-16: playhead display |
| All 27 keys, stopped | The bol palette: black = core 11 bols, white = the rest and groups |

### 7.3 Screens

| Screen | Reached by | Picture | Knobs |
|---|---|---|---|
| 1 Home, playing | HOME | Taal chakra: a dot per matra, marks outside, current matra large; big bol in the centre with pulsing rings; bayan and dayan meters | Tabla, tanpura 1, tanpura 2, shruti box levels |
| 2 Home, auditioning a bol | A key pressed while the tabla is stopped | Home's chakra, dimmed at sam; for about a second a card in the centre shows the two drums lit where the bol strikes them, and the bol | The same four levels |
| 3 Taal and variation | SEQ | Taal list with matra counts; vibhag blocks with marks; theka in Bhatkhande text; variation list (prakars), with the laya versions each has and the one playing marked | Humanise time, humanise strength, auto period, land on sam or vibhag |
| 4 Tanpura: strings | ENV (LFO for tanpura 2) | Strings between nut and bridge, glowing as plucked | Swara, cents, level of the selected string; cycle length |
| 5 Tanpura: jawari and tone | ENV, third press | Harmonics of the ringing string, with the jawari band sweeping down | Jawari, settle time, brightness, decay (SEL: body, filter, drift) |
| 6 Shruti box | EDIT | Bellows that breathe; two octaves of reeds, open ones filled | Breathing depth, rate, brightness, beating |
| 7 Global | GLO | Big Sa (with cents and Hz) and big tempo (with laya); A4, shruti scheme, MIDI rows | Sa, cents, tempo, dayan offset |
| 8 Help card | Hold any button 1 s | A card over the dimmed page, bordered in the instrument's colour | None |

### 7.4 Intensity and tihai keys

The tabla gets a second performance dial beside tempo. Tempo sets how fast the matras go; **intensity** sets how many strokes fill each matra. White keys 1-8 use it to land a tihai on sam, with a build-up over up to eight cycles.

**Intensity, 1 to 100.** Agreed: 50 is the variation as written; the dial thins below and fills above. It acts on the chosen variation, every cycle, without changing the tempo:

| Intensity | What plays |
|---|---|
| 1 | Sam, and one more stroke: the start of khali (or, where sam is khali, the first tali). Like vilambit |
| about 25 | The first stroke of each vibhag |
| 50 | The variation exactly as written |
| about 75 | The theka, with half the matras doubled (DhaGe, TiTa) |
| 100 | Every matra four strokes, TiRaKiTa style, the theka's bol kept on the beat |

- **Thinning (below 50):** each stroke of the theka gets a rank when the library is built: sam first, then vibhag starts, then the rest. Lower intensity drops the lowest-ranked strokes first, so the taal's shape (sam, tali, khali) always survives.
- **Filling (above 50):** each matra gets filler strokes from a small table of fillers per bol (DhaGe, TiTa, TiRaKiTa). Higher intensity fills more matras, those leading into the next vibhag first, then splits them finer (2, then 3, then 4 strokes).
- **Never mechanical:** which matras are filled at a given intensity varies a little from cycle to cycle with the humanise seed (G-2).
- **Changes:** a turn is heard from the next matra, so the dial feels live; it never moves sam.

**Tihai keys (white keys 1-8, while playing).** They replace the TIHAI black key.

- **Key 1:** the variation's tihai, with no build-up, ending on the next sam it fits before.
- **Keys 2-8:** build up over N cycles, counted from the next sam. Intensity rises from where the dial is to 100, and the Nth cycle ends with the tihai, its last bol on sam.
- **After the tihai:** on that sam, intensity goes back to the dial's value.
- **Key lights count down:** keys 1 to N light, and one goes out at each sam. Pressing the lit key again cancels; another key replaces it (the last press wins).

Keys 9-16 keep showing the playhead. The black key the TIHAI control used is spare for now.

**On Home:** ALGO turns intensity, beside SELECT for tempo, so the two performance dials sit together. Variations stay on the black keys (VAR 1-5), so Home loses nothing. The top-left corner shows intensity (the variation name moves under the bol); the top-right shows the countdown ("TIHAI IN 2", with eight lights matching the keys); small dots inside the chakra show how many strokes each matra has.

This also changes Section 2 (new requirements), Section 3 (stroke rank and fillers), Section 5 (the sequencer and library) and Section 6 (the build-up flow, and the TIHAI black key's removal); they now include it (FR-50 to FR-52).

### 7.5 Open questions

All answered by the owner.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-28~~ | ~~Chakra: sam fixed at the top, or the ring turning?~~ | | **Answer:** sam fixed at the top; the playhead goes round |
| ~~Q-29~~ | ~~A separate stopped screen, or one Home?~~ | | **Answer:** one Home; the drums picture shows briefly in the centre when a bol is auditioned |
| ~~Q-30~~ | ~~Should PRESET on Home also change the taal?~~ | | **Answer:** no; the taal changes only on the Taal page. Revisit later if needed |
| ~~Q-31~~ | ~~How do the two tanpuras' pages open?~~ | | **Answer:** option C: ENV opens tanpura 1, LFO tanpura 2, and Link (on by default) applies strings and sound edits to both, while pan, detune and pluck offset stay per tanpura (FR-53) |
| ~~Q-32~~ | ~~Jawari picture: harmonics or a vibrating string?~~ | | **Answer:** prototype both in M4 and decide on the device |
| ~~Q-33~~ | ~~On the shruti page, with the tabla stopped, do keys open and close reeds?~~ | | **Answer:** yes |
| ~~Q-34~~ | ~~Adjustable A4 reference?~~ | | **Answer:** adjustable, 415-466 Hz |
| ~~Q-35~~ | ~~What wins for a held PLAY: start everything, or help?~~ | | **Answer:** start everything; PLAY has no help card (its help is on Home's card) |
| ~~Q-36~~ | ~~How are build-up cycles counted?~~ | | **Answer:** in full cycles from the next sam |
| ~~Q-37~~ | ~~Intensity after the tihai?~~ | | **Answer:** back to the dial's value |
| ~~Q-38~~ | ~~Is intensity 50 the variation as written?~~ | | **Answer:** yes; thinning below, filling above |
| ~~Q-39~~ | ~~Which control turns intensity on Home?~~ | | **Answer:** ALGO |
| ~~Q-40~~ | ~~Where do the laya versions of a theka live?~~ | | **Answer:** the tempo picks the version (vilambit, madhya, drut), switching at sam; intensity thins or fills whichever is playing, 50 being as written (FR-52) |

---

</details>

---

## 8. Data and state

Saves are (param id, value) lists with version and CRC; ids never renumbered. Data area: 244 KB tabla bank (32 kHz 4-bit ADPCM, 2-3 takes per stroke, about 12 s), user file A/B (16 setups, 16+16 presets), session, platform objects; XDATA1 kept for user taals. About 105 KB of the 336 KB RAM pool used.

<details><summary><b>✅ Agreed</b> · show section</summary>

Riyaz keeps four kinds of data: **built-in data** compiled into the firmware (taals, factory presets), the **tabla sample bank** in the resource region, the **user's saved data** in flash (session, setups, presets), and **live state** in RAM. Every saved record is a list of (param id, value) pairs with a version and a checksum, and **param ids are never renumbered**, so any later Riyaz reads any earlier save.

### 8.1 What is stored

| Data | Lives in | Lifetime | Schema / version | Migration |
|---|---|---|---|---|
| Taal library (15 taals, 5+ variations, fills, tihais, bol table, key palette) | App image (flash), generated from Bhatkhande text (D-2) | Per firmware release | C tables; about 25 KB | None: replaced with the firmware |
| Factory tanpura and shruti presets | App image | Per release | Param id/value lists | None |
| Tabla sample bank | Resource region in the data area (D-4) | Written with each install; replaced only when the bank changes | Bank format (7.3), `version` field | A firmware refuses a bank whose major version it doesn't know, and says so |
| Session | Store object `OBJ_SESSION` (two 4 KB sectors, A/B) | Until changed; auto-saved when silent (Q-22) | `{magic "RYZS", version, length, crc, taal, variation, n, (u16 id, f32 value) x n}` | By id: unknown ids skipped, missing ids take defaults, values clamped to the current range |
| Setups (16), tanpura presets (16), shruti presets (16) | One user file (fm1-base `plat_file`, A/B copies) in the data area | Until the user overwrites them | Same record shape as the session, one per slot; presets store tanpura ids relative to tanpura 1's block, so a preset loads into either tanpura | By id, as the session |
| Panel calibration, Bluetooth pairing | Platform objects `OBJ_PANEL`, `OBJ_BLE` | The unit's own | fm1-base | fm1-base |
| Live state: params, transport, voices, strings, reeds, reverb | RAM (params in .bss; buffers in the 336 KB pool) | Until power-off | In code | None |

### 8.2 Flash map

The data area (0x97000 to 0xDFFFF, 292 KB) holds everything of ours; XDATA1 (92 KB) is kept free for the editor's user taals later.

| Range | Size | Holds |
|---|---|---|
| 0x97000 - 0xD1FFF | 244 KB | Resource region: tabla sample bank |
| 0xD2000 - 0xD5FFF | 16 KB | User file copy A (setups and presets) |
| 0xD6000 - 0xD9FFF | 16 KB | User file copy B |
| 0xDA000 - 0xDBFFF | 8 KB | `OBJ_SESSION` (A/B) |
| 0xDC000 - 0xDDFFF | 8 KB | `OBJ_PANEL` (platform) |
| 0xDE000 - 0xDFFFF | 8 KB | `OBJ_BLE` (platform, Bluetooth MIDI pairing) |
| 0xE5000 - 0xFBFFF (XDATA1) | 92 KB | Reserved: user taals (G-4, later). Keeps fm1-base's rule for bytes 0xF00-0xF07 of each sector |

### 8.3 Tabla sample bank format

```text
header   magic "RYZB", version (major.minor), sample_rate, n_strokes, n_takes, crc32 of all that follows
strokes  per stroke: id, drum (dayan | bayan), first take, take count, flags (closed: chokes its drum)
takes    per take:   offset, frames, root_hz, gain, glide_cents, glide_ms, source id
sources  per source: licence ("CC0"), author, Freesound id; also written to SOUNDS.md (QR-11)
data     IMA ADPCM, 4 bits per sample, mono, in blocks of 256 samples that each restart the decoder
```

- 4-bit IMA ADPCM keeps quality close to 16-bit for percussion and is cheap to decode in the render; blocks let a voice start at any take without decoding from the beginning.
- The build packs the bank from WAV files and a manifest, trims each take to a 1.2 s maximum with a fade below −60 dB, normalises loudness per stroke, and refuses a bank that exceeds 244 KB.

**Budget:** 244 KB at 4 bits is about 488,000 samples: **15 s of audio at 32 kHz**, or 11 s at 44.1 kHz. A plausible set: 5 ringing strokes (Na, Tin, Tun, Ge, Ghe) x 2 takes x ~0.9 s = 9 s, plus 5 closed strokes (Te, Re, Tas, Ke, Kat) x 3 takes x ~0.2 s = 3 s: 12 s, which fits at 32 kHz (Q-24).

### 8.4 RAM

| What | Where | Size (estimate) |
|---|---|---|
| Params (about 250 floats), events, session | .bss | about 3 KB |
| Tanpura strings: 2 x 6 strings, a 1024-sample delay line each | pool | 48 KB |
| Shruti box reeds (oscillators, no buffers) | .bss | under 1 KB |
| Reverb (full) and chorus | pool | about 40 KB (about 16 KB in reduced mode) |
| Tabla voices (12) | .bss | about 1 KB |
| Render buffers: dry, send and the second core's own, 256 frames stereo | pool | about 16 KB |
| UI canvas and font cache | .bss (fm1-base) | as fm1-base |
| **Total in the 336 KB pool** | | **about 105 KB**: plenty of room |

### 8.5 Derived state versus source of truth

- **Source of truth:** params and the taal and variation indices (in the session); the library; the bank.
- **Derived, never saved:** the transport position, the sequencer's read position and queue, voice and string state, meters, the screen.
- The UI never keeps its own copy of a value; it draws from params each frame.

### 8.6 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-24~~ | ~~Sample rate and takes per stroke?~~ | | **Answer:** 32 kHz; 2 takes of each ringing stroke, 3 of each closed one (about 12 s) |
| ~~Q-25~~ | ~~Backup and sharing of setups and presets?~~ | | **Answer:** later (Could), through fm1-base's companion services |

---

</details>

---

## 9. Cross-cutting concerns

Unit tests on the Mac for every sound and data module; scripted simulator runs measured from WAV (timing, tuning, clicks); device tests for CPU, both flash chips, install and return to stock; listening tests by the owner; thekas reviewed by a tabla player. Each core at most 70 % busy. Private GitHub repo until release, CI on every push, signed releases.

<details><summary><b>✅ Agreed</b> · show section</summary>

Most of Riyaz is testable on a Mac: the sound modules have no platform calls, the sequencer's randomness is seeded, and fm1-base's host simulator runs the whole app from a script. What only the device can show (CPU load, flash chips, install and return to stock) and what only ears can judge (realism) get their own named tests.

| Concern | Approach |
|---|---|
| Error handling | The render never fails: every instrument checks its output once a block and resets itself if it isn't finite (no NaN or runaway); denormals are flushed. A missing or bad sample bank silences the tabla and says why; drones carry on. A failed save keeps the previous record (A/B copies) and shows "SAVE FAILED". A flash write never happens while sound plays (Q-22). Out-of-range values are clamped, never rejected |
| Testing: unit (host, C) | `library` checker (vibhags add up, every fill and tihai ends on sam, every bol exists) runs on every build. `transport`: tempo changes keep phase continuous; 10 and 360 matras/min. `sequencer`: with a fixed seed, events are identical cycle to cycle at humanise 0; queued changes start or end exactly on sam; humanise never crosses sam. `tuning`: Sa and swaras within 0.1 cent. `store`: a record from an older version (fixture) loads by id; a torn record is ignored. `bank`: header, CRC, take lookup, ADPCM decode against reference output |
| Testing: integration (host simulator) | fm1-base's scripted simulator runs the app: start, stop on sam, queue a tihai, change tempo while playing, power-cycle, follow MIDI clock; records WAV files. A script measures from the WAV: stroke times against the grid (QR-2: jitter 1 ms or less), Sa from the drones (FR-3: within 3 cents), no clicks at parameter changes (largest sample-to-sample jump) |
| Testing: device | On a real FM-1, before each release: render time per core (fm1-base dbgstats) with everything on at 360 matras/min for 10 minutes, no dropouts (QR-8); save and reload on an old-chip (0x856014) and a new-chip (0xB36014) unit (QR-9); install from stock V15 and from another firmware, and return to stock (QR-10) |
| Testing: listening | The owner compares, at each milestone, against reference recordings: tabla against a live tabla recording (QR-3), tanpura against CC0 tanpura recordings (QR-5), shruti box against the CC0 shruti box (QR-6). Results go in Section 13 |
| Testing: not covered | Musical correctness of each built-in theka and tihai is checked by a tabla player's review, not by code (the checker only proves they land on sam). The first-time-user test (QR-12) is by hand |
| Performance | Budget per 256-frame block (5.8 ms): each core at most 70 % busy at worst case. Render hot paths go in RAM (`PLAT_RAM_CODE`) and DSP files are compiled at -O2 (fm1.toml `o2`). Measured on the device from the first milestone (R-6). The UI redraws only what changed, at 30 frames per second or more (QR-13) |
| Accessibility | No screen reader (NG-1). Text and the cycle are readable from 1 m (FR-9): large bol, high-contrast colours; colour is never the only signal for state (sam, tali and khali also have their X, numbers and 0) |
| Security and privacy | No personal data. Bluetooth MIDI pairing is fm1-base's. Not otherwise applicable |
| Observability | A hidden debug page (hold HOME + SEL): CPU per core, voices in use, dropouts, bank status, second-core state. fm1-base's crash log and load history (dbgstats) are read over USB-MIDI. Development builds may enable the USB console for logs |
| Internationalisation | English UI; bols in Latin script as in Bhatkhande text books. Devanagari bols on screen could come later (Could); not applicable now |
| Licensing | Riyaz GPL-3.0; fm1-base and felucca-bsp MPL-2.0 (compatible). Every sample's source and licence is in the bank's source table and in SOUNDS.md; `fmhub.json` declares `sounds` (QR-11) |
| Build, deploy and CI | Its own GitHub repository, with fm1-base as a git submodule. `tools/build.py` builds the firmware (JieLi toolchain in Docker on macOS), the host simulator and the browser emulator. CI (GitHub Actions) runs the unit tests and simulator scripts on every push; releases are built and signed by the shared FM-1 builder (zvenson/fm1-build) so the Firmware Hub shows "built from source". Its own `FM-1_` identity, registered with the hub. Versions are semantic: a bank or saved-record format change bumps the minor version at least |

### 9.1 Open questions

> [!IMPORTANT]
> These block this section from being agreed. A recommendation is not an answer.

| ID | Question | Options | Recommendation |
|---|---|---|---|
| ~~Q-26~~ | ~~Who checks the thekas, fills and tihais?~~ | | **Answer:** the owner, plus at least one tabla player before the first public release |
| ~~Q-27~~ | ~~Repository location and visibility?~~ | | **Answer:** the owner's GitHub account, private until the first release, then public |

---

</details>

---

## 10. Decisions

### D-1: Sound sources: sampled tabla, synthesised tanpura and shruti box

- **Status:** accepted (owner, 2026-12-05)
- **Context:** The owner wants real-sounding tabla and a tanpura whose sound can be shaped by many parameters. CC0 tabla one-shots exist; CC0 tanpura and shruti recordings are only full cycles or short clips at fixed pitches.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | All samples | Most realistic | Tanpura can't be shaped per string; drone loops audible; retuning by resampling; flash budget tight |
  | All synthesised | Fully shapeable, tiny, any Sa, no rights questions | Tabla realism is hard to reach |
  | Sampled tabla, synthesised drones | Realistic tabla; drones fully shapeable and tuned to any Sa; flash goes to the tabla | Two kinds of sound engine to build; the synthesised tanpura must be good enough (R-5) |

- **Decision:** Tabla from samples. Tanpura and shruti box synthesised, to begin with.
- **Consequences:** All the flash budget for sound data goes to tabla strokes. Tanpura parameters (first string, per-string level, pluck speed, jawari, brightness) become synthesis parameters. Tabla may move to synthesis later if samples prove limiting.

---

### D-2: Taals written in Bhatkhande plain text

- **Status:** accepted (owner, 2026-12-05)
- **Context:** The built-in library needs 15 taals with 5+ variations, each with fills and tihais, written by people who know tabla. No machine-readable tabla standard exists; Bhatkhande notation is what books and teachers use.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | Bhatkhande plain text | Readable by any tabla player; thekas copy from books with little change; matches Tabla Focus, Taal Studio and Taalika | We write the parser and checker |
  | Tabalchi JSON | An existing format | Tiny adoption; no tali or khali marks; verbose |
  | C tables by hand | No tooling | Unreadable, error-prone |

- **Decision:** Bhatkhande plain text: space between matras, a bar between vibhags, marks `X 2 0 3`, `/` between bols sharing a matra, `-` silence, `S` hold, with a header line per taal and variation. The build parses and checks it (vibhags add up, fills and tihais land on sam) and compiles it into tables.
- **Consequences:** Contributors can add taals without C. The editor (G-4) can import and export the same text.

---

### D-3: Two cores, with a reduced one-core mode

- **Status:** accepted (owner, 2026-12-05)
- **Context:** Two tanpuras, the shruti box, tabla voices and reverb may not fit in one core's time (R-6). fm1-base's second core can take half the render, but may fail to start.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | Fit everything on one core | Simplest, no failure mode | Lower sound quality for everyone |
  | Two cores; restart on failure | Full quality | A failing unit restarts in a loop |
  | Two cores; reduced mode on failure | Full quality normally; still usable | Two configurations to test |

- **Decision:** Design for two cores (`cpu2 = true`, `cpu2_fallback = true`). If the second core doesn't run, Riyaz plays with one tanpura and a smaller reverb, and says so on screen.
- **Consequences:** The engine splits the render into two independent halves (drones on the second core, tabla and fx on the first). Tests run both modes.

### D-4: Tabla samples in the resource region

- **Status:** accepted (owner, 2026-12-05)
- **Context:** The app slot is 581 KB for code and data. Samples are the biggest data.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | Compiled into the app | Simplest | Competes with code for 581 KB |
  | fm1-base resource region | Up to about 290 KB outside the app slot; carried in the same package and written by the update loader; the host and web builds have it built in | `plat_res` returns nothing until the region is written, so the app must cope without it |

- **Decision:** The sample bank goes in the resource region (`resources =` in fm1.toml, with `backup = true`).
- **Consequences:** If the bank is missing or torn, the tabla is silent and the screen says so; drones still work. The bank format carries its own header, version and checksum.

---

### D-5: Build on fm1-base

- **Status:** accepted (owner, 2026-12-05)
- **Context:** Riyaz needs the screen, keys, audio, MIDI, storage, two cores and an installer on the FM-1.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | fm1-base (on felucca-bsp) | Complete platform; host simulator and browser emulator; two cores; resource region; MPL-2.0; used by LOOM-8, CTL-1 and Radio | Beta: its interface may change before 1.0 |
  | Felucca as a base | Mature, many users | A whole firmware to cut down; GPL; no clean app contract |
  | M-VAVE's FM1 Open SDK | Official | Windows-only build; binary engine under separate terms; built around M-VAVE's synth |

- **Decision:** fm1-base, pinned to a known commit as a git submodule.
- **Consequences:** Riyaz follows fm1-base's app contract; upgrading fm1-base is a deliberate step with tests (R-8).

### D-6: The sequencer runs inside the audio render

- **Status:** accepted (owner, 2026-12-05)
- **Context:** Timing jitter must be 1 ms or less (QR-2); the frame loop runs at about 60 Hz (16 ms) and can be delayed by drawing.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | Sequencer in the render | Sample-accurate; independent of drawing | Must never block or allocate |
  | Sequencer in the frame loop, events stamped ahead | Simpler code | Jitter up to a frame unless it schedules ahead; drawing stalls show up as late strokes |

- **Decision:** In the render, emitting events at frame offsets within each block.
- **Consequences:** The library is read-only data the render can walk safely; changes arrive as events and apply at sam.

### D-7: One parameter registry

- **Status:** accepted (owner, 2026-12-05)
- **Context:** About 250 adjustable values across four instruments, with presets, setups, undo, reset, help cards and saved records.
- **Options:**

  | Option | Pros | Cons |
  |---|---|---|
  | One registry of Params | Every feature works the same way for every knob; saved records by id survive versions | A table to keep up to date |
  | Per-instrument structs | Natural in C | Presets, undo, help and saving written again for each |

- **Decision:** One registry (Section 5.1).
- **Consequences:** Param ids are permanent; adding a parameter is one table entry.

### D-8: Licence GPL-3.0

- **Status:** accepted (owner, 2026-12-05)
- **Context:** fm1-base is MPL-2.0 and allows any licence for an app; most FM-1 firmwares on the hub are GPL-3.0.
- **Decision:** GPL-3.0 for Riyaz's own files; fm1-base's files stay MPL-2.0.
- **Consequences:** Derivatives stay open; GPL code from other firmwares (e.g. a reverb) may be reused.

---

## 11. Risks and open questions

| ID | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| R-1 | The only CC0 tabla one-shot set found (mmiron "tabla bols", Freesound pack 8162, 26 sounds). Checked in full (2026-12-08): it has the bayan's Ghe (8 takes) and Ke (3) as well as Na, Tun, Te, Re and Tas; only Tin and Kat are missing | Medium | Medium | An open Na stands in for Tin and Ke for Kat (app/sounds/manifest.txt); the voice plays a stroke's nearest relative when it has none; until the files are downloaded the packer synthesises stand-ins |
| ~~R-2~~ | ~~CC0 tanpura recordings are full cycles, not single plucks~~ | | | Retired: tanpura is synthesised (D-1) |
| ~~R-3~~ | ~~The only CC0 shruti box is 11 s long, pitch unknown~~ | | | Retired: shruti box is synthesised (D-1) |
| R-5 | A synthesised tanpura may sound thin or electronic next to sampled tabla; jawari (the bridge buzz) is the hard part to model | Medium | High | Prototype and listen early (first milestone); compare against the CC0 recordings as a reference |
| R-6 | Two tanpuras (8 to 12 strings), the shruti box, tabla voices and a reverb may not all fit in the chip's processing time at 44.1 kHz | Medium | High | Measure early in the first milestone; use the FM-1's second core (fm1-base supports it); cheaper string models or shared reverb if needed |
| R-7 | Writing 15 taals x 5+ variations, each with fills and tihais (over 150 phrases), correctly is a large authoring job | High | High | Start from published thekas and prakars; the build checker catches structural errors; a tabla player reviews (Q-26); ship fewer variations first if needed |
| R-8 | fm1-base is beta; its interface may change | Medium | Medium | Pin the submodule; upgrade deliberately with the test suite |
| R-9 | The JieLi toolchain is Linux x86-64; on an Apple-silicon Mac it runs in Docker under emulation, which may be slow or fail | Medium | Medium | Check in the first milestone; CI on GitHub Actions (Linux x86-64) as the fallback build machine |
| R-10 | Retuning dayan samples far from their recorded pitch (more than a few semitones) sounds unnatural | Medium | Medium | Prefer recordings near the common Sa range; limit the shift (Section 5.5); record or source takes at two pitches if needed |
| R-4 | Freesound downloads need a logged-in account, so the owner has to download the chosen files | Certain | Low | Owner downloads the list we agree on |

| ID | Open question | Blocks | Owner |
|---|---|---|---|
| ~~Q-1~~ | ~~Primary user~~: practising and performing soloist | Section 1 | resolved |
| ~~Q-2~~ | ~~MIDI sync~~: core | Section 1 | resolved |
| ~~Q-3~~ | ~~Name~~: Riyaz | Section 1 | resolved |
| ~~Q-4~~ | ~~Screen reader~~: no | Section 1 | resolved |
| ~~Q-5~~ | ~~Taal list in FR-4~~ | Section 2 | resolved |
| ~~Q-6~~ | ~~Tempo range 10-720~~ | Section 2 | resolved |
| ~~Q-7~~ | ~~Tabla follows Sa?~~ | Section 2 | resolved |
| ~~Q-8~~ | ~~Just-intonation shruti presets?~~ | Section 2 | resolved |
| ~~Q-9~~ | ~~Fixed bol mapping, or per-variation (gharana) override?~~ | Section 3 | resolved |
| ~~Q-10~~ | ~~Grouped bols: one per slot or as a unit?~~ | Section 3 | resolved |
| ~~Q-11~~ | ~~Ghe with pitch glide (meend)?~~ | Section 3 | resolved |
| ~~Q-12~~ | ~~Saved named setups?~~ | Section 3 | resolved |
| ~~Q-13~~ | ~~Behaviour when the second core can't start~~ | Section 4 | resolved |
| ~~Q-14~~ | ~~Where the tabla samples live~~ | Section 4 | resolved |
| ~~Q-15~~ | ~~Authoring format for built-in taals~~ | Section 4 | resolved |
| ~~Q-16~~ | ~~Auto-save or SAVE~~ | Section 5 | resolved |
| ~~Q-17~~ | ~~Tabla polyphony~~ | Section 5 | resolved |
| ~~Q-18~~ | ~~Live black-key strokes layered over the theka~~ | Section 5 | resolved |
| ~~Q-19~~ | ~~Black keys while playing; audition when stopped?~~ | Section 5 | resolved |
| ~~Q-20~~ | ~~White keys extend the bol palette when stopped?~~ | Section 5 | resolved |
| ~~Q-21~~ | ~~How stop sounds~~ | Section 6 | resolved |
| ~~Q-22~~ | ~~When auto-save runs, given flash writes silence sound~~ | Section 6 | resolved |
| ~~Q-23~~ | ~~MIDI clocks per matra~~ | Section 6 | resolved |
| ~~Q-24~~ | ~~Sample rate and takes per stroke~~ | Section 8 | resolved |
| ~~Q-25~~ | ~~Backup and sharing of setups and presets~~ | Section 8 | resolved |
| ~~Q-26~~ | ~~Who reviews the thekas, fills and tihais musically~~ | Section 9 | resolved |
| ~~Q-27~~ | ~~Repository location and visibility~~ | Section 9 | resolved |
| ~~Q-28~~ | ~~Chakra orientation~~ | Section 7 | resolved |
| ~~Q-29~~ | ~~Separate stopped screen or one Home~~ | Section 7 | resolved |
| ~~Q-30~~ | ~~Taal change from Home~~ | Section 7 | resolved |
| ~~Q-31~~ | ~~One or two buttons for the tanpuras~~ | Section 7 | resolved |
| ~~Q-32~~ | ~~Jawari picture~~ | Section 7 | resolved |
| ~~Q-33~~ | ~~Keys open reeds on the shruti page~~ | Section 7 | resolved |
| ~~Q-34~~ | ~~Adjustable A4~~ | Section 7 | resolved |
| ~~Q-35~~ | ~~PLAY hold: start everything or help~~ | Section 7 | resolved |
| ~~Q-36~~ | ~~How build-up cycles are counted~~ | Section 7 | resolved |
| ~~Q-37~~ | ~~Intensity after the tihai~~ | Section 7 | resolved |
| ~~Q-38~~ | ~~Intensity 50 = as written~~ | Section 7 | resolved |
| ~~Q-39~~ | ~~Which control turns intensity on Home~~ | Section 7 | resolved |
| ~~Q-40~~ | ~~Where laya versions live~~ | Section 7 | resolved |

---

## 12. Delivery plan

Each milestone leaves a working firmware that installs and returns to stock. The riskiest parts come first: the toolchain (R-9), drone sound and CPU (R-5, R-6), then the samples (R-1).

### M0: Foundations

- [x] Private GitHub repository with fm1-base as a pinned submodule; GPL-3.0 licence; this design doc
- [x] Build the fm1-base template for the host simulator and for the device (Docker); CI on GitHub Actions
- [x] Install on an FM-1 over USB (from LOOM-8, 2026-12-08): boots as RIYAZ, identity FM-1_1700
- [ ] Return to another firmware (LOOM-8 or stock) from Riyaz
- [ ] Register the `FM-1_17` identity with the Firmware Hub (before release)

### M1: Drone sound and CPU (risks R-5, R-6)

- [x] One synthesised tanpura with the core controls (strings, cycle, jawari, decay, brightness) and the shruti box with reeds and bellows (simulator; every string and reed within 3 cents)
- [ ] Two cores running: drones on the second core (done in code and the simulator); render time measured on the device with two tanpuras, shruti and a reverb
- [ ] Listening test against CC0 recordings (QR-5, QR-6); go or rethink the string model

### M2: Tabla sound (risk R-1)

- [ ] Download the CC0 strokes into app/sounds/mmiron (owner)
- [x] Bank packer (WAV + manifest to bank, SOUNDS.md); resource region; stand-in strokes until the recordings are in
- [x] 12-voice tabla with takes, Sa retuning, chokes and meend (unit tests: dayan on Sa within 3 cents)
- [ ] Listening test with the recordings (QR-3)

### M3: Taal engine

- [x] Bhatkhande text parser and build checker; transport; sequencer with queued changes, stop on sam, humanise, intensity, tihai keys and laya versions chosen by tempo
- [x] Teentaal, Keherwa and Rupak with a theka, a fill and a tihai each (plus Ektaal, Jhaptaal, Dadra); timing measured in unit tests: within half a sample of the grid (QR-2)

### M4: The UI

- [ ] Page framework in LOOM-8's style: header, knob strip, hints, press-again paging, help cards, HOME + knob reset, colours
- [ ] Taal chakra and stroke graphics; tanpura and shruti pages with moving pictures; black keys as live controls and the 27-key bol palette when stopped
- [ ] First-time-user test (QR-12)

### M5: Full drones and saving

- [ ] Both tanpuras with every parameter, pan and offset; full shruti box; factory presets
- [ ] Session auto-save when silent; setups and presets; undo

### M6: The library

- [ ] All 15 taals, 5+ variations each, with fills and tihais; auto mode
- [ ] Review by a tabla player (Q-26)

### M7: MIDI

- [ ] Clock, start and stop in and out over USB, Bluetooth and TRS; clocks-per-matra setting; drift test (QR-7)

### M8: First release

- [ ] Device tests on both flash chips, from V15 and another firmware (QR-9, QR-10); 10-minute load test (QR-8)
- [ ] Manual, browser emulator and site; fmhub.json and SOUNDS.md; signed release via zvenson/fm1-build; repository public; hub submission

### Later

- [ ] The sequence editor (G-4) and user taals
- [ ] Backup and sharing of setups and presets (Q-25)
- [ ] Gharana styles (NG-7), Devanagari bols, more taals

---

## 13. Review

<!-- Review mode only. Delete in design mode until the first review. -->

**Reviewed:** `<commit / branch / PR>` against `<this doc vX | spec | principles only>` on YYYY-MM-DD.

### 13.1 Traceability

| Requirement | Implemented in | Tested by | Status |
|---|---|---|---|
| FR-1 | `path/to/file:line` | `tests/...` | ✅ met / ⚠️ partial / ❌ missing |

### 13.2 Findings

| # | Severity | Location | Finding | Breaks | Fix |
|---|---|---|---|---|---|
| 1 | blocker / major / minor / nit | `path:line` | | FR-x / principle | |

### 13.3 Verdict

<!-- One paragraph: ready / ready with fixes / needs redesign, and the three things that matter most. -->

---

## 14. Glossary and references

References for the taal text format (Q-15): [Tabla Focus: Bhatkhande and Paluskar notation](https://www.tablafocus.com/studio/taal-guide/theory/notation); [Taal Studio CREATING_TAALS.md](https://github.com/revolutionibus/sargam-and-taal/blob/main/CREATING_TAALS.md) (MIT); [Taalika](https://github.com/shabo92/taalika); [Tabalchi .tabla JSON](https://github.com/shreyanmitra/Tabalchi) (BSD-3); [taaltrainer taal.js](https://github.com/draarivpatel-ui/taaltrainer/blob/main/js/engine/taal.js) (MIT); [Bolscript](https://github.com/hannesold/bolscript).

| Term | Meaning |
|---|---|
| | |

<!-- Footnotes for sources go at the bottom, e.g. [^1]. -->
