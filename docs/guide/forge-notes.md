# Forge Notes: client markup without a server

> **In short:**
> - **File > Export Forge Notes...** writes one page, `notes.html`, that your client opens in any browser: offline,
>   with nothing to install and no account.
> - They draw on the model, add arrows, circles, text and pins with comment threads, save views, and send you back
>   a small `forge-notes.json`.
> - **File > Import Forge Notes...** shows it all on your model as an overlay, with a list of views and pins.
>   **Play notes** flies from note to note. Your mesh is never changed.

You decide where the page lives: attach it to an email, put the folder on your studio's server or a drive you
share. Nothing goes through SculptForge's servers, so a password, an expiry date or who can see it are whatever
your own host gives you.

## Send it

1. Choose **File > Export Forge Notes...**. (In the Classic layout, turn on **Show newer menu rows** in
   **Edit > Preferences > Interface** to see it.)
2. Fill in what the page shows:
   - **Title**, **Artist or studio** and a **Logo** for the page's header.
   - **Notes**: what you want your client to look at.
   - **Preview**: how many triangles the page's model has. More shows finer detail; fewer opens faster on a phone.
     The window shows the page's size: under about 25 MB it can go by email.
   - **Look**: how the page shows the model at first: **Clay**, **Lit** or **Gold**. Your client can switch, and
     vertex paint shows in every look.
   - **Turntable stills**: six pictures around the model, as your viewport shows it.
   - **Before / after...**: an earlier version (a model, a project, or the `model_preview.glb` of an earlier
     round's folder). Your client drags a line across the model to compare the two.
   - **Include the full-resolution model**: off unless you want your client to have your full mesh as
     `model_full.glb`.
3. Click **Choose folder and export...** and pick an empty folder. **Open the page** shows it as your client will
   see it.

The folder holds `notes.html` (everything the client needs is inside it), `model_preview.glb`, `scene.txt` and
the stills. Send the folder, or just `notes.html`.

## What your client does

The page opens on the model swaying slowly around its front. A first touch or click stops it; **Frame** (or
<kbd>F</kbd>) brings that front view back.

- **View**: drag to turn the model, right drag or <kbd>Shift</kbd> + drag to pan, the wheel or a pinch to zoom.
- **Pen**: draw on the surface. The line stays on the model as it turns; a pen's pressure makes it thinner or
  thicker.
- **Arrow**: drag from the tail to the spot it points at.
- **Circle**: drag out from the centre. The circle is laid onto the surface, so it follows a cheek or a brow.
- **Text**: click the model, then type a note.
- **Pin**: click the model to start a comment thread. Anyone who opens the page can reply, and tick
  **Resolved**.
- **Measure**: click two points (the units are under **Notes**).
- **Views**: turn the model to an angle and **Save view**. The view keeps the markup made since the last one.
- Six colours, the **Clay**, **Lit** or **Gold** look, the wireframe and a turntable are in the top bar. **List**
  shows the markup, pins, views and your notes; it opens by itself when a pin or a view is added.

The client's name goes on everything they add. Their work stays in their browser until they press
**Save notes**, which downloads `forge-notes.json` for them to send back to you. The page never sends anything
anywhere.

## Read the notes

Choose **File > Import Forge Notes...** and pick the `forge-notes.json`. The markup appears on your model and the
**Forge Notes** panel opens:

- **Views**: click one to fly there; only its markup shows. **Show all markup** brings everything back.
- **Pins**: click one to fly to it and read its thread. Tick the box to mark it resolved; **Save** writes that
  back into the notes file.
- **Markup**: every line, arrow, circle and note, with who made it.
- **Show on the model** hides or shows the overlay.

**Play notes** turns the notes into a presentation: the camera flies to each saved view and its notes appear
one after another, then to each pin outside them. <kbd>Right</kbd> and <kbd>Left</kbd> step, <kbd>Space</kbd>
pauses, <kbd>Esc</kbd> stops.

Everything is placed on the model itself, not on the screen, so notes on an earlier version land in the right
place on today's model too.

## Privacy and safety

- The page contains only what you see in the export window: the preview model, the stills, the title, your
  notes and the names of your Parts. No file paths, no user or computer names.
- The page runs only its own code, can't load anything from the internet and can't send anything to it.
- A notes file is read as plain data: text from it is only ever shown as text, and a file that is too big or
  has too much in it is refused.
