# The taal library

Each file is one taal in Bhatkhande plain text (DESIGN.md decision D-2). `tools/gen_taals.py` checks the files and
compiles them into `app/core/taals_gen.c`; CI fails if the committed tables differ from what the files make.

```
taal NAME
vibhags 4 4 4 4          # matras in each vibhag; they add up to the taal's matras
marks X 2 0 3            # X sam, a number for a tali, 0 khali, X0 a sam that is also khali (Rupak)
laya 60 200              # optional: vilambit below 60 matras per minute, drut above 200 (FR-52)

variation NAME           # the theka or a prakar; 5 or more per taal by the first release (FR-5)
madhya   Dha Dhin Dhin Dha | Dha Dhin Dhin Dha | Dha Tin Tin Ta | Ta Dhin Dhin Dha
vilambit ...             # optional laya versions: the tempo picks one (FR-52)
drut     ...
fill     ...             # a fill and a tihai each, written so the last matra is the next cycle's sam
tihai    ...
```

- A space separates matras; `|` marks a vibhag boundary (checked where present).
- `/` separates the bols inside one matra: `Dha/Ge` is two equal parts, `Ti/Ra/Ki/Ta` four (up to 8).
- `-` is silence, `S` holds the previous bol.
- `!` after a bol accents it (`Dha!`): 3 dB over the emphasis the sequencer gives every beat (sam strongest, khali
  lighter, off-beats softer). Fills rise into sam and tihais grow phrase by phrase on their own.
- Bol names are case-insensitive and must be in `BOLS` in `tools/gen_taals.py`.

The fills, tihais and the vilambit and drut versions here are first drafts for the engine; a tabla player reviews the
library before the first public release (Q-26).
