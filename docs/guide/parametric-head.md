# Parametric Head

> **In short:**
> - A realistic human head you shape before you sculpt: Masculine - Feminine, an Ancestry mix, Strength, named expressions
>   (Smile, Frown, Wink...), and fine sliders for the face, mouth and eyes.
> - **Random Face** for a new person, **Reset** to go back, double-click a slider to put it back.
> - **Sculpt It** divides it twice, ready for brushes. **Shape Again** goes back to the sliders.

The Parametric Head starts you on a believable head instead of a sphere. It comes from a statistical model of real
human heads learned from 3D scans, so every slider setting stays a plausible face. It is five [Parts](parts.md):
**Head** (the skin, with the neck and the inside of the mouth), **Left Eye**, **Right Eye**, **Teeth** (with the
gums) and **Tongue**, all quads with UVs and closed (no holes: the bust cut is capped). It is about 34 cm from the
base of the neck to the top, in centimetres, standing on the ground and looking at the front view. The eyes, teeth,
gums, tongue and the inside of the mouth are coloured so they read at a glance; the skin is left white for you to
paint. It is mirror-symmetric, and every slider except the one-eyed ones keeps it so: X symmetry works from the
first stroke.

## Start one

- **File > New from Starter Mesh > New Parametric Head**.
- **Library** (<kbd>,</kbd>) **> Tool > Starter meshes > Parametric Head**.
- **Tool > Parametric Head > New Parametric Head**, or <kbd>F3</kbd> and type *parametric*.

It replaces the scene (you are asked to save first), and **Tool > Parametric Head** opens with the sliders.

## Shape the face

- **Masculine - Feminine**: -1 is the average masculine face's shape and 1 the average feminine one's, as the model
  learned them from the scans; 0 is in between. Out to -2 or 2 it goes as far again, an exaggeration.
- **Ancestry**: four sliders that mix **African**, **Asian**, **European** and **Middle Eastern**. These are the four
  groups the head model (Google's GNM) was trained with. Each slider is a weight and only the proportions count: all
  four equal (the start) is an even mix, one at 1 and the rest at 0 is that group's average face, and mixing them
  gives in-between faces. The differences are subtle, as between real people; the shape sliders refine from there.
- **Strength**: how far the face is from the average head, as a multiple of everything above and the face shapes:
  1 is as set, 0 the average head, up to 3 a caricature. The model's differences between people are subtle, so
  turning this up makes a face's character read at a glance.

> **What to expect.** On a bald, single-colour clay head, faces differ less than you might think: there is no hair,
> skin tone or eyebrows to tell people apart, and the model's average masculine and feminine faces, and its four
> ancestry groups, differ by only a few millimetres. At Strength 1 several heads can look like relatives; 1.5 to 2
> reads as different people. From about 2 upward the fine skin detail in the model is exaggerated too, so creases
> can crinkle around the eyes and nose: smooth them after **Sculpt It**, or turn Strength down.
- **Random Face** picks a new, natural face (a random Masculine - Feminine, Ancestry mix and shape at Strength 1.5, so
  random people look clearly different); click again for another. **Reset Face** goes back to the average head.
- **More face shapes**: 40 sliders, each one way real heads differ. The first ones change the most (overall size,
  the proportions of the skull, jaw and face); later ones change finer features. They run from -2 to 2 (two
  standard deviations: still a real-looking person at either end).

Click a slider to set it, drag to change it, double-click to put it back (0, or the even mix for Ancestry).

## Expression

**Named expressions** set the whole face at once: Smile, Wide Smile, Frown, Surprise, Disgust, Snarl, Squint,
Scrunch, Wide Mouth, Pucker, Oh, Puff Cheeks, Cheeks In, Lips In, Wink Left and Wink Right. An open mouth shows the
teeth and tongue. **Reset Expression** gives a neutral face.

**Mouth and eye sliders** fine-tune it: **Mouth** sliders open the jaw and move the lips and cheeks; **Eyes** sliders
close, squint and widen the lids. **Both eyes alike** (on) moves both as mirror images; turn it off for a set per
eye (a wink turns it off for you).

The sliders reshape the head as you drag. They are not undo steps: Reset and double-click are the way back.

## Sculpt it

**Sculpt It** divides every Part twice (about 250,000 polygons on the head; [subdivision levels](subdivision-levels.md)
let you step down to the cage) and the sliders stop: it is a sculpt now. **Shape Again** makes a new Parametric Head
with the settings you last sculpted from, back on the sliders (the sculpting is discarded, so save it first if you
want it).

Sculpting the head, dividing it yourself or adding a [sculpt layer](layers.md) also ends the sliders. For blend
shapes for animation, use [Facial shapes](facial-shapes.md) on the finished sculpt.

## For scripts and AI

`new_parametric_head` (`shape`, `expression`: lists of numbers; `feminine`; `ancestry`: 4 weights; `strength`; `preset`: a
named expression; `seed`: a random face; `levels`) and `parametric_head_shape` (reshape the unsculpted head) are
commands like any other ([Scripting](scripting.md)).

**Head from face points (Experimental).** `parametric_head_from_landmarks` (`landmarks`: a JSON text with 729 dense
face points per picture, from one to 16 pictures of the same person; `relaxed`: on by default; off when the pictures show an expression) fits a new
Parametric Head to them: shape, expression and the head's pose in each picture. Several pictures from different
sides give a much closer likeness than one; one picture is a rough likeness. It runs on your computer and nothing is
sent anywhere. There is no button for it yet: a face-point finder in the app comes later. It needs a face-point model
(about 33 MB) that SculptForge downloads once, only when you click to use it and agree: only from SculptForge's own
release, signed with the same key as its updates, and checked before it's used. Nothing is uploaded, and a setting
deletes the model again. **Only use pictures of yourself or of someone who agreed.**

## How it is made

Everything is computed on your computer from data built into SculptForge; nothing is downloaded and no images are
made. The head is a linear model: a template plus weighted shapes. The named expressions, Masculine - Feminine,
Ancestry and Random Face come from the head model's small pre-trained "sampler" networks, which were run once when
SculptForge was built: only their results (slider values) ship, and SculptForge runs no neural network.

## Credit

Head model: GNM Head by Google, Apache-2.0, reduced and modified by SculptForge (the licence and the list of changes
are in the installed THIRD_PARTY_NOTICES.md).
