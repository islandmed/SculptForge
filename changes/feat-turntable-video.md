---
whats_new: **Turntable video and GIF**: **File > Export > Turntable video...** turns your model once round into an MP4 or a looping GIF (or PNG frames for an editor), smooth and loop-ready.
highlight: Turntable video and GIF export
tour: none (an export, no slide)
added: **Turntable video and GIF** (File > Export): the model turned once round, 360 degrees, into ONE file to post. MP4 (H.264,
  30 or 60 fps, 480 to 2160 px) or a GIF (25, 20 or 10 fps, up to 960 px, one palette so colours don't shimmer, repeats
  forever), 2 to 30 seconds, Wide, Square or Tall, a Dark, Light or (GIF and PNG frames) Transparent background, an even
  speed or ease in/out, from your view's tilt with the whole model framed. Every frame is drawn offline at an exact
  360 / N degree step with the full mesh, and the last is one step short of the first, so it plays and loops without
  stutter. Shows the time so far with Stop, and says the file's size when done (it suggests a smaller size past 20 MB).
  Without ffmpeg it writes PNG frames and shows the one command that makes the video, with a Copy button.
added: `turntable_video path=out.mp4|out.gif seconds= size= fps= shape= background= ease= frames_only=` for scripts and the AI
  assistant (`wait=true` waits in the app); `sculptforge-cli` draws it on the CPU with no window or GPU. The guide's Export
  chapter shows how to loop a GIF on social sites.
testers:
  - Any OS with ffmpeg: File > Export > Turntable video..., leave the defaults, Export. Play the MP4: one even turn, no stutter, and
    it repeats with no pause or jump at the seam.
  - Choose GIF, Transparent, Square; Export; open the GIF in a browser: it loops forever, the background is see-through, it is small.
  - Without ffmpeg (rename it, or SCULPTFORGE_FFMPEG=/none): Export writes PNG frames and shows the command with a Copy button.
---
Reviewers: the in-app render uses the view's renderer at 4x MSAA (renderToImage), a transparent background is two renders (over
black and white) matted; sculptforge-cli draws 2x2 supersampled orthographic clay like save_image.
