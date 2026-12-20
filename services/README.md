# services

Small pieces that run on a server rather than on your computer. SculptForge itself has no servers of its own; these
are the helpers. The desktop app depends on neither; the Android app's membership check uses the sign-in service.

| Folder | What |
|---|---|
| [link-worker](link-worker/README.md) | A Cloudflare Worker that carries one encrypted message (the phone's WebRTC answer) back to the desktop while they pair. It cannot read or forge it. The desktop falls back to a public relay when it is down |
| [member-worker](member-worker/README.md) | Member sign-in for the Android app: checks a member code and answers with a signed token that lasts at most 14 days, and hands members the Android download |

Link relay design: [docs/phone-link.md](../docs/phone-link.md) (desktop side is in [src/link](../src/link/README.md)). Sign-in design: [docs/design/member-signin.md](../docs/design/member-signin.md).
