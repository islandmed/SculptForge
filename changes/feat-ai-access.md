---
whats_new: **AI tools stay connected**: in Live mode, an AI tool whose link drops comes back on its next step without asking you again (within 10 minutes, once), and the **Allow this AI step?** dialog offers **Allow for this session** for sculpt and edit steps, listed in the AI connected badge with **Revoke**.
added: **Live mode reconnect**: when the link to an AI tool drops while both sides keep running, the same AI tool reconnects on its next step within 10 minutes without the Approve dialog. It gets one try; Disconnect, turning Live mode off, a new approval or quitting ends it, and a restarted AI tool asks again. The status line says "AI tool reconnected" and the audit log notes each reconnect (Requested by Ohmio).
added: **Allow for this session** on the Allow this AI step? dialog, for sculpt and edit steps only (starting a new scene over unsaved changes): that kind of step stops asking until the AI tool disconnects, and the scene it replaces is kept first (File > Recover AI-replaced scene opens the latest of the last 3; three per connection, the fourth asks again). The AI connected badge lists each one with Revoke. Exports, deleting, files outside the project, overwrites, saving over the project, scripts, plugins and the network always ask; nothing is saved to the project or the settings (Requested by Ohmio).
member_request: true
testers:
  - Any OS: Preferences > AI > Let AI tools control this window on; connect an AI tool and approve it; restart SculptForge: the AI tool's next step asks for approval again (no reconnect across a restart).
  - Any OS: with an AI tool connected, sculpt a little (unsaved), ask it for a new sphere: the dialog shows Allow for this session; click it, ask for another new sphere: no dialog; the badge lists it; Revoke, ask again: the dialog is back.
  - Any OS: Allow for this session never shows for an export outside the project folder, a macro or Generate 3D.
---
Owner-approved narrow design (cto, ai-access-PARKED): one client at a time, no stored grants, no new port or listener.
