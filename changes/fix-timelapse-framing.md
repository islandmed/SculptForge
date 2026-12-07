---
fixed: **Export timelapse** frames the whole model in every frame. The turntable used the live view's camera and the model's bounds at the one step you were on, so a history where the model moves or grows (a Part moved part-way, a big sculpt) came out as empty frames or a close-up of a flat patch. It is now fitted to the bounds of the whole history, one distance and one centre for the whole video, whatever the live view (zoom, orthographic, roll, pan). Reported by Fenix.
testers:
  - Any OS: sculpt a model, move it with the Gizmo, sculpt more, Sculpt Timeline > Export timelapse; the whole model is in view from the first frame to the last, also after zooming in or switching to an orthographic view first.
---
Camera::turntable (render/Camera.cpp) fits the cylinder the box sweeps as the camera turns; App::timelapseCamera samples the
history's bounds (up to 24 steps). Tests: camera_turntable_holds_the_box_at_every_yaw, ui timelapse_framing.
