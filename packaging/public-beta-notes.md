<!-- public beta 0.17.0-beta.1 -->
**We've changed the sculpting engine, and we'd like you to test it.** On heavy models, the Standard brush now works in a new way.

**To try the new engine:**

1. **Open your heavy model with File > Open** (not Import or Append).
2. **Press X to turn Symmetry off**; it's on when SculptForge starts.
3. **Sculpt with the Standard brush, raising the surface, with Intensity at 50 or below.** Stronger strokes, carving (Alt) and Clay still use the old engine.

**On surfaces you see at an angle, a stroke's sides can differ from the old engine's: little up to 30 degrees, by up to about a quarter of the stroke's height at 45 degrees and about a third at 60. The more directly you look at the spot, the smaller the difference, so turn the model towards you.**

The label at the bottom left says when a stroke still used the old engine, and why.

We don't know yet how it holds up on your computer, with your pen and your models, so please try it and tell us: what feels right, what feels wrong, and what breaks.

It's a beta. Symmetry, masks, layers and Micro levels don't use the new engine yet; those strokes work as before. You may notice a short hitch after you lift the pen. You can switch the new engine off any time, and the beta keeps its own settings beside your normal SculptForge. Please work on copies and keep backups.

**Good to know in this beta:**

- Strokes above Intensity 50 still use the old engine.
- Parts beside or behind the stroke, that you can't see while you paint, can move, stretch or lose detail. Turn the model and look before you save; undo takes it back. This only affects parts closer than the brush's radius, so a smaller brush helps near thin parts.
- On very heavy models, fast strokes can come out stronger than you're used to: the old engine skips parts of a fast stroke when it can't keep up, the new one doesn't. If it's too much, lower Intensity.
- On very large triangles, such as a flat base, a small brush can show a stroke that is gone when you lift the pen: there are no points under it to move.
- On very heavy models, saving and undo can wait a few seconds after several big strokes in a row.
- Pressing Alt in the middle of a stroke has no effect until the next stroke.
- Right after a big stroke, a press just beside the model turns the view instead of waiting for the pen to reach it.
- Heavy models need a lot of memory: after many big strokes on a 28 million triangle model we saw up to 14 GB in use on a 16 GB Mac. Save often and close other big programs.

For Windows, macOS and Linux.

### Install it beside your normal SculptForge

Nothing here replaces the SculptForge you have.

On macOS and Linux your library folder (Documents/SculptForge) is shared with your normal SculptForge; only the settings are separate. **Save Snapshot keeps only the ten newest snapshots there, from both apps together, and deletes older ones: copy any you want to keep to another folder first.**

| System | File | How |
|---|---|---|
| Windows 10/11 | `SculptForge-0.17.0-windows-x86_64.zip` | Unpack it into a new folder and start `bin\sculptforge.exe` in it. If SmartScreen appears: **More info**, then **Run anyway**. |
| macOS 11+ | `SculptForge-0.17.0-darwin-universal.dmg` | Open it and drag SculptForge into a new folder, not into Applications: it has the same name as your normal one and would replace it. This beta is not notarized by Apple. Start it once, close the warning, then go to **System Settings > Privacy & Security** and choose **Open Anyway**. macOS asks once for access to your Documents folder: your SculptForge library is there. |
| Linux, PC | `SculptForge-0.17.0-x86_64.AppImage` or `SculptForge-0.17.0-linux-x86_64.tar.gz` | AppImage: make it executable and start it. Archive: unpack it into a new folder and start `bin/sculptforge` in it. |
| Linux, ARM | `SculptForge-0.17.0-aarch64.AppImage` or `SculptForge-0.17.0-linux-arm64.tar.gz` | The same. |

**To switch the new engine off:** the button **New engine**, at the bottom left of the view. **To go back:** delete the beta's folder and start your normal SculptForge.

**Tell us how it went**, in #bug-reports on [Discord](https://discord.gg/gWrYkEmQhH) or in [a GitHub issue](https://github.com/islandmed/SculptForge/issues/new/choose): your computer, graphics card, pen and the size of your model.

The checksums are in `SHA256SUMS.txt`, signed in `SHA256SUMS.txt.sig`.
