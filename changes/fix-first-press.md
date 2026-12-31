---
fixed: The first stroke on a heavy model answers sooner: the graphics card is made ready while the pen is near.
---
- render/PictureSurface: begin() in pieces; beginAhead() does them one a frame before the press, begin() only what is missing. stale() whenever the held picture is drawn over.
- app/ScreenFirst.cpp, screenFirstNear(): after the depths are begun, the card's side, a piece a frame.
- The mark a crash needs (pictureTrial) is a small file of its own, picture-strokes-in-use, written by a thread while the pen is near; it was all of ui.json, written by the first press, which would stand still while another program held that file. The card begins nothing ahead before the mark is on disk; a press doesn't wait. Gone at a normal close. SF_PICTURE_MARK_MS: a slow disk, for the test.
- SF_PICTURE_AHEAD=begun compares what was begun ahead with what the press makes, to the bit; begun-old never throws it away (the control).
- core/ScreenSculpt, Taken::makeRoom: room for the first dab's copies of the points that go along (36 bytes a point) is made while the pen rests, 2.4 MB a frame; the press only fills it.
- app/ScreenFirst.cpp, screenFirstGather(): the model's connected pieces before that room, and with a mirror on too: it was refused as a whole there, so a stroke right after the mirror was turned off waited up to 20 ms for them.
- core/ScreenSculpt, planeUnder(): the first, coarsest set of a stroke's first plane is only counted (countOn): it was nearly always too coarse, and its normals and its plane were made for nothing.
