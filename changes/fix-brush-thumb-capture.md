---
fixed: A custom brush's tile on the shelf no longer turns into a picture. Use a brush for the first time while an image alpha is on (a photo or an "Alpha from viewport" capture) and the brush strokes with that alpha as before, but its tile now stays the clay ball instead of showing the picture. A brush's tile still shows an alpha you pick for that brush.
testers:
  - Windows: load an image as the Alpha, make a brush in Brush Lab, use it; its shelf tile stays the clay ball, and still does after a restart. Then pick another alpha while it is active: the tile shows that alpha pressed into the ball.
---
Member report (free bug lane). The tile showed the alpha the brush took over from the brush before it, by the thumbnail-shows-alpha rule; the take-over is now remembered in the brush's settings (`alpha_inherited`) so the tile and the strokes stay separate. A brush the member gave an alpha of its own still shows it by design.
