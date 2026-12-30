---
fixed: The first stroke on a heavy model answers sooner: the graphics card is made ready while the pen is near.
---
- render/PictureSurface: begin() in pieces; beginAhead() does them one a frame before the press, begin() only what is missing. stale() whenever the held picture is drawn over.
- app/ScreenFirst.cpp, screenFirstNear(): after the depths are begun, the card's side; the settings that must be on disk before the first stroke are written there too.
- SF_PICTURE_AHEAD=begun compares what was begun ahead with what the press makes, to the bit; begun-old never throws it away (the control).
