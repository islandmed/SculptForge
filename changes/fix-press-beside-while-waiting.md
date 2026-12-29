---
fixed: On heavy models a press just beside the model right after a quick stroke draws again once the pen reaches the model; it turned the view.
---
- App's press while strokes on the picture wait asks the picture for a place within kPartPickTolerance (AirStroke.h nearPress, shared with App::pressNearPart): then it waits for them and is an ordinary press.
