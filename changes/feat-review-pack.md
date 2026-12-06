---
whats_new: **Forge Notes**: **File > Export Forge Notes...** writes one page your client opens in any browser, offline, with nothing to install and no account. They draw on the model, add arrows, circles, text and pins with comment threads, save views and wipe between versions; **File > Import Forge Notes...** shows their notes on your model and **Play notes** flies from one to the next. Your mesh is never changed.
highlight: Forge Notes: client markup with no server and no account
added: **Forge Notes** (File > Export Forge Notes..., File > Import Forge Notes...): a self-contained `notes.html` (WebGL, no libraries, works offline from a folder, an email attachment or any web host; its Content Security Policy runs only its own code and allows no connections) with the decimated preview model, turntable stills, the artist's title, name, logo and notes, and an optional earlier version for a before / after wipe. The reviewer draws pen lines on the surface (pen pressure, smoothing and taper), arrows, circles, text callouts and pins with comment threads, saves camera views, measures, and downloads `forge-notes.json`. Importing it shows the markup as an overlay with a Forge Notes panel (views, pins with threads and Resolved saved back to the file, markup list) and Play notes (arrow keys step). Script and AI tool: `export_forge_notes`. See the guide's Forge Notes chapter.
testers:
  - Any OS: File > Export Forge Notes..., export a sculpt to an empty folder; open notes.html by double-clicking it in Chrome, Edge, Firefox and Safari: the model turns, the Pen draws on the surface and stays on it while you orbit.
  - iPad or a pen tablet: open notes.html, draw with the pen: harder pressure = thicker line, ends taper.
  - Add a pin with a comment, a text note, an arrow and a saved view, press Save notes; in SculptForge File > Import Forge Notes... the same marks sit on the model; Play notes flies to the view; Right arrow steps on.
  - Export again with Before / after... set to the first folder's model_preview.glb: the page's Before / after button shows a line to drag.
---
Branch feat/review-pack. The viewer is assets/review/viewer.{html,css,js}, CSP-hashed in core/ReviewPack.cpp; the
notes parser is fuzzed in sf_fuzz_parsers (forge_notes).
