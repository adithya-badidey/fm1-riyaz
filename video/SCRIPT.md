# Riyaz: the video

About 2:10, 1920 × 1080. Everything on the screen and everything you hear is the firmware itself, running in the simulator.

| Time | On screen | Narration |
|---|---|---|
| 0:00 | **Riyaz.** Title card. The tanpuras fade in. | (no voice) |
| 0:05 | **Set your Sa.** OCT+ twice, then OCT− once. | This is the FM-1, running Riyaz. Start with your Sa. One button moves it a semitone, and both tanpuras come with it. |
| 0:16 | **Two tanpuras.** ENV to the jawari page. K1 down to nothing, then up to 95. | There's one on each side. This page is the jawari, the buzz of the bridge. Turn it down and the strings go plain. Turn it up, and it opens out. |
| 0:28 | **Now the tabla.** HOME, then PLAY. Teentaal starts on sam. | Teentaal, sixteen matras. Sam is at the top and khali is at the bottom. The bol in the middle is the one you're hearing. |
| 0:41 | **Intensity.** ALGO up to 85, down to 20, back to 50. | This dial is intensity. The speed stays the same while the tabla fills in. Turn it down, and it leaves you room. |
| 0:53 | **Ask for a tihai.** White key 2. The screen counts down; the tihai lands on sam at about 1:12. No talking over it. | Press a key and you get a tihai. This one builds for two cycles. Listen for sam. |
| 1:16 | **Fifteen taals.** SEQ, PRESET to Rupak, HOME. It changes at the next sam. | There are fifteen taals. This is Rupak. It has seven matras, and its sam is khali. |
| 1:25 | **It slows down with you.** SELECT from 160 down to 52. The screen says VILAMBIT. | When you slow down, the theka changes, as it would with a player. This is vilambit. |
| 1:40 | **Shruti box.** Tabla stops. EDIT, PLAY, then a key opens Ga and closes it again. | The shruti box gives you a reed for every key. Open the ones you want. |
| 1:50 | **Or play it yourself.** ARP. Dha Dhin Dhin Dha, TiRaKiTa, Dha, by hand. | And every bol is under your fingers. |
| 1:58 | **Riyaz.** End card with the address. | Riyaz is free and open source. Play it in your browser, or install it on your FM-1 from Chrome. |

## The voice

The draft uses the Mac's built-in voice as a stand-in. To use your own, record one file per narrated scene (`02.wav` to `11.wav`, by the row's number in the table) and run

    python3 video/make_video.py OUT_DIR --voice YOUR_FOLDER

Each scene stretches to fit your pace. To change the words or the playing, edit `scenes.json`.
