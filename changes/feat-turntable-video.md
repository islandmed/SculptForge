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
  An MP4 needs nothing installed on Windows, macOS and iPad (the system's own encoder); a GIF, and an MP4 on Linux, use
  ffmpeg, with the timelapse's steps to get it, or PNG frames now with the one command that makes the video.
added: `turntable_video path=out.mp4|out.gif seconds= size= fps= shape= background= ease= frames_only=` for scripts and the AI
  assistant (`wait=true` waits in the app); `sculptforge-cli` draws it on the CPU with no window or GPU. The guide's Export
  chapter shows how to loop a GIF on social sites.
testers:
  - Windows 10/11 or macOS WITHOUT ffmpeg (Linux: with ffmpeg): File > Export > Turntable video..., leave the defaults, Export. Play the MP4: one even turn, no stutter, and
    it repeats with no pause or jump at the seam.
  - Choose GIF, Transparent, Square; Export; open the GIF in a browser: it loops forever, the background is see-through, it is small.
  - GIF without ffmpeg (rename it, or SCULPTFORGE_FFMPEG=/none): Export shows the steps to get it (Copy command, Pick ffmpeg..., Check again goes on), Save PNG frames instead, and on Windows/macOS Make an MP4 instead.
---
Reviewers: the in-app render uses the view's renderer at 4x MSAA (renderToImage), a transparent background is two renders (over
black and white) matted; sculptforge-cli draws 2x2 supersampled orthographic clay like save_image. An MP4 goes through ai/VideoEncoder with
osEncoder (Media Foundation / AVFoundation; AVFoundation now writes the index first, as ffmpeg's +faststart); ffmpeg is started by argv, never a shell.
