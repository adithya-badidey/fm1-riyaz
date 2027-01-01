# Riyaz: the demo video

60 seconds, 1920 × 1080, no voice-over. One continuous take in Rupak: everything on the screen and everything you hear is the
firmware itself, running in the simulator.

| Time | Caption | What the hands do | What you hear |
|---|---|---|---|
| 0:00 | **Riyãz.** Tabla, tanpura and shruti box for the M-VAVE FM-1 | Hold PLAY | Silence, then everything starts as the card goes |
| 0:03 | **Everything at once** | | Rupak at 160, both tanpuras, shruti box |
| 0:09 | **High fidelity, fully tuned** | OCT+ twice | Everything moves up, C# to D# |
| 0:16 | **Fully customizable tanpura** | ENV to Jawari; K1 down, then up | The buzz closes, then opens out |
| 0:25 | **Fully customizable shruti box** | EDIT; open Ga; K3 down, then up | A new reed; the tone softens, then brightens |
| 0:33 | **15 taals**, all listed | SEQ | Rupak carries on |
| 0:37 | **Fully customizable tabla** | HOME; ALGO down, up, then back | A few strokes, then a full, busy theka |
| 0:45 | **End with a tihai**, and what the other keys do | Black key 3 | Three cycles of build-up; the tihai stops on sam at 0:55 |
| 0:55 | **Riyãz.** riyaz.adithyab.in | The card fades in as the tihai lands | The drones ring on, then fade |

To change the words, timing or playing, edit `scenes.json`, then run `python3 video/make_video.py OUT_DIR` and copy its
`riyaz.mp4` to `app/site/riyaz-demo.mp4`, which the website and the hub both show.
