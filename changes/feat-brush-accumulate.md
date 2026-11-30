---
whats_new: "**Accumulate** (**Sculpt > Brush**): a switch for each building brush (Draw, Clay, Inflate, Crease, Pinch, Sharp Crease). Off, a stroke that crosses itself or turns back no longer piles up: a point moves at most as far as one dab moves it. On is how it always worked."
highlight: Accumulate off, so a stroke never piles up over itself
added: "**Accumulate** (**Sculpt > Brush**, the action `draw.accumulate`): each brush's own switch, on by default (as before). Off, within one stroke a vertex ends no further from where the stroke found it than the strongest single dab moved it, so crossings and passes back over the same spot leave one dab's worth; a single pass is shallower too, as its own dabs overlap (raise Intensity); the next stroke builds on it again. For Draw, Clay, Inflate, Crease, Pinch and Sharp Crease (the checkbox is hidden for the others and for custom brushes). While a stroke runs with Accumulate off it holds 20 bytes per vertex (about 0.56 GB on a 28-million-vertex Part), freed when the stroke ends; on holds nothing extra. Kept per brush by Save Brush Settings and in the project; not with dynamic topology or on micro levels."
testers:
  - "Any OS: pick Draw, untick Sculpt > Brush > Accumulate, and scribble a figure of eight over one spot in one stroke; the crossing is no higher than the rest of the line. Tick it again; the crossing rises."
  - "Any OS: with Accumulate off, make a second stroke over the first; it adds to it. Pick Smooth or Move; no Accumulate checkbox. Pick Draw again; it is still off. Restart; still off if Save Brush Settings was used."
---
Per-brush Accumulate, tests/test_brush_accumulate.cpp.
