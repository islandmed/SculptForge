# Working with DAZ Studio and Poser

> **In short:**
> - **Send to SculptForge** in DAZ Studio or Poser brings a figure or prop over, true to size.
> - Sculpt, then click **Send back** on the top bar; **Get from SculptForge** there makes it a morph.
> - Nothing to install by hand: SculptForge sets the two scripts up for you.

The two scripts are by **RAMWorks & Claude** (RAMWolff's bridge), used under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) and changed for SculptForge: it sets them up, there is no
folder or program to choose, and a figure goes to the SculptForge that is already open. The DAZ Studio version was
written and tested by its authors on DAZ Studio 4.24 on Windows; the Poser version is a test build for Poser 11 to 14.
**The changed scripts have not been run inside DAZ Studio or Poser yet.** If something fails there, please tell us.

## Set up, once

1. In SculptForge choose **File > DAZ Studio and Poser > Set up in DAZ Studio...** (or **Set up in Poser...**).
2. Pick your DAZ Studio content library (the folder that holds `data`, `People`, `Props`), or Poser's own folder
   (the one that holds `Runtime`; under `Program Files` Windows may refuse, then copy the files there yourself from a
   set-up into another folder).
3. SculptForge lists the files it will write and where. Click **Set up**. A file there that someone changed stays
   as it is unless you tick **Replace the changed files**.

Set up again after moving SculptForge, or after an update that says the scripts changed.

## A round trip

1. Select one figure, clothing item or prop. In DAZ Studio: **Content Library > Scripts > RAMWorks >
   RAMWorks SculptForge Bridge > Send to SculptForge**. In Poser: **Scripts > RAMWorks SculptForge Bridge >
   Send to SculptForge**, then choose the whole figure or the selected body part.
2. SculptForge opens (or the one already open loads it): a new Part, or the Part it came from before.
3. Sculpt. Add subdivision levels for detail as much as you like: the base level goes back.
4. Click **Send back to DAZ Studio** (or **Poser**) on the top bar, or **File > DAZ Studio and Poser > Send back**.
5. There, keep the same item selected and run **Get from SculptForge**: it makes a new morph (in DAZ Studio it can
   update the base geometry instead).

## The points must stay the same

A morph moves the points that are already there, so what goes back must have the same points in the same order.
Sculpting, smoothing, masking, layers, painting and **Add Level** leave the points as they are.

These change them: **Quad Remesh**, **remesh**, **decimate**, cuts, and sculpting with dynamic topology on. SculptForge
says so when you turn dynamic topology on, and right after a step that changed the points, and **Send back** then
writes nothing.

The way back: **Undo** until before that step. If the step is gone (you closed the project since), duplicate the
Part, send the figure again, and use **Project Detail** to carry your sculpt over from the copy.

## Where the files go

One folder in SculptForge's own user data (`daz`), and nothing else: no ports, no connections, and nothing in it is
ever run. The set-up writes its path into the two scripts. **Get automatically** (on by default) loads a figure as
soon as it is written; turn it off to load with **Get from DAZ Studio or Poser**. A saved project remembers that its
figure came from there, so **Send back** works after reopening it.

From scripts: `daz_receive` and `daz_send` (both take `folder=`; see [Scripting](scripting.md)).
