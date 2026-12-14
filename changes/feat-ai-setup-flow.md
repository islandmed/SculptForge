---
whats_new: **Generate 3D setup in three clicks**: paste a key and it is saved at once (**Key saved** with its last four characters), press **Generate 3D model**, then **Allow and generate** in one confirm that shows where the image goes and who pays (fal.ai bills your own key; see fal.ai's pricing page). Drop an image on the panel or the window to start; extra settings are folded under **Options**.
highlight: Generate 3D: paste a key, generate, done
tour: none (the Generate 3D panel has no tour slide)
changed: **Generate 3D** is simpler to set up: a key applies when you paste it or press Enter and shows **Key saved (...)**
  with **Remove key** (no **Save settings** step; the service and model are kept as you choose them); an image drops onto
  a labelled drop zone or anywhere on the window; the line above **Generate 3D model** says which host it sends to and
  who bills it; the first-time confirm is one **Allow and generate** button that says what is sent, where, and who
  pays; Model id, Candidates, Remove flat background and the result choice are folded under **Options**; progress shows
  the time so far.
changed: **Preferences > AI > Online AI services** has **Allow** beside each service, not only **Revoke**.
fixed: An AI tool's **Allow this AI step?** for Generate 3D or the AI Brush now shows the host and who pays, and its
  Allow also allows that service, so the step is no longer refused right after you allowed it. The refusal a script
  gets names the exact buttons that allow the service.
fixed: On a new phone the one-time **Tap to show the tools** bubble no longer covers a window you open while it shows (Generate 3D's Model list).
changed: A Part made by an AI tool's **image_to_3d** is named **Generated**, as the Generate 3D panel names it.
testers:
  - Any OS: Generate 3D > Service fal.ai; paste a key: "Key saved (...abcd)" appears without pressing anything; restart, it is still there.
  - Press Generate 3D model: one confirm with the host (queue.fal.run) and who pays; Allow and generate starts it; the next Generate does not ask.
  - Edit > Preferences > AI: Allow and Revoke work per service; after Revoke the panel asks again.
  - Connect an AI tool (Help > Connect an AI tool), ask it to generate with fal.ai: the dialog shows the host and who pays, and after Allow it runs.
---
Reviewers: CODEOWNERS (cto) for src/ai/Consent.* and PanelAiLink.cpp (consent + live dialog). No new network paths; keys stay in the keychain.
