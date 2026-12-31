<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/readme/banner-dark.png">
    <img src="docs/images/readme/banner-light.png" width="800" alt="SculptForge, the free, open-source sculpting app for Linux, macOS and Windows. Built by Artists, for Artists. Lion head: CC0 scan from Poly Haven by Tina, restyled with AI.">
  </picture>
</p>


<p align="center">
  <strong>New in 0.16.27:</strong> fixes a crash with the Cloth brush on models of two million points or more (<a href="https://sculptforge.app/guide/sculpting.html#cloth-brush">how it works</a>)
</p>

<p align="center">
  <a href="https://github.com/islandmed/SculptForge/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/islandmed/SculptForge/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/islandmed/SculptForge/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/islandmed/SculptForge?color=f28c3c"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue"></a>
  <img alt="Platforms" src="https://img.shields.io/badge/platforms-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20Android-555">
  <a href="https://sourceforge.net/projects/sculptforge/"><img alt="SourceForge Rising Star" src="https://a.fsdn.com/con/app/syndication/badge_img_direct/oss-rising-star/oss-rising-star/?variant_id=sf" height="28"></a>
</p>

**Sculpt with the brushes, symmetry and navigation you already know.** Free, open source, no subscription, no account on Windows, macOS and Linux.

- **Fast and native:** starts instantly, works offline, on Linux, macOS and Windows, free for everyone. Now on Android: try the whole app for 7 days, then a one-time unlock. iPad is coming.
- **Free AI, built in:** describe a brush and Brush Lab builds it, or turn a sketch or a description into a sculptable model.
- **Made for pipelines:** LOD chains, blend shapes, Send to Unreal, Blender, OpenUSD, FBX and glTF.

<p align="center">
  <b><a href="https://github.com/islandmed/SculptForge/releases/latest">Download</a></b> ·
  <a href="https://sculptforge.app/guide/">Guide</a> ·
  <a href="https://discord.gg/gWrYkEmQhH">Discord</a>
</p>

<p align="center">
  <img src="docs/images/readme/loop-vdm.gif" width="640" alt="Stamping vector displacement spikes onto a sphere in SculptForge">
</p>

## Install

**[Download for Windows](https://github.com/islandmed/SculptForge/releases/latest/download/SculptForge-windows-x86_64-setup.exe)** ·
**[Download for macOS](https://github.com/islandmed/SculptForge/releases/latest/download/SculptForge-macos.dmg)** ·
**[Download for Linux](https://github.com/islandmed/SculptForge/releases/latest/download/SculptForge-linux-x86_64.AppImage)** (AppImage, x86_64)

SculptForge for Android is on [Google Play](https://play.google.com/store/apps/details?id=org.sculptforge.app): try the whole app for 7 days, then a one-time unlock. This is the first Android version; an update with fixes follows. iPad is coming. Windows, macOS and Linux stay free for everyone.

Every link gets the newest version straight from GitHub. **[install/](install/README.md)** lists every package (.deb, .rpm, ARM64, portable .zip, Arch). Or install with one command:

```sh
# macOS / Linux
curl -fsSL https://raw.githubusercontent.com/islandmed/SculptForge/main/install/install.sh | sh
```

```powershell
# Windows (PowerShell)
irm https://raw.githubusercontent.com/islandmed/SculptForge/main/install/install.ps1 | iex

# Windows (Scoop; the portable .zip, updated with `scoop update sculptforge`)
scoop bucket add sculptforge https://github.com/islandmed/scoop-sculptforge
scoop install sculptforge
```

The builds aren't code-signed yet:
- **macOS:** right-click the app and choose **Open** the first time
- **Windows:** if SmartScreen appears, choose **More info → Run anyway**

Studio builds ([Rez](packaging/rez/package.py)), older versions and checksums are on the [releases page](https://github.com/islandmed/SculptForge/releases).

## More

[Features](docs/features.md) · [Pipelines and automation](docs/pipelines.md) · [Controls](docs/controls.md) · [Building from source](docs/building.md) · [Project layout](docs/project-layout.md) · [Studios](docs/studios.md)

Video review by [askNK](https://www.youtube.com/watch?v=8oMCKB_7TRs). If sculptforge.app is blocked on your network, the [guide is on GitHub](docs/guide/index.md) too.

## Privacy

SculptForge has no telemetry, no account and no servers of its own. Once a day it can check whether a newer version is out (a small file from the website; nothing about you is sent, and Preferences > Updates turns it off). In versions after 0.16.23, Show SculptForge on Discord is on for new installs on macOS and Linux, and the Windows installer asks (ticked by default); it is off in 0.16.23 and earlier. When on, the Discord app on your computer is told that you're sculpting, painting or idle, never a file name (Preferences > Integrations turns it off). On a shared Windows PC, the installer's choice applies to everyone who has no saved setting yet. AI features are optional and talk directly to the service you choose; [what is sent where](docs/ai-services.md).

## Membership

The desktop app for Windows, macOS and Linux is free for everyone: nothing in it is ever paywalled, and every desktop release stays free; bug-fix and security releases go out to all the same day. Now on Android: try the whole app for 7 days, then a one-time unlock. iPad is coming.

- **[Member](https://sculptforge.app/support.html?utm_campaign=github)** ($5 / month or $48 / year, cancel anytime):
  - Early builds: the next version before everyone else (from SculptForge 2027, each release about two weeks early)
  - The monthly feature vote: pick what we build next
  - Member Requests: one guaranteed request a month, built first and credited to you
  - A personal 20% code for the shop, the #members channel on Discord, and your name in the [credits](https://sculptforge.app/supporters.html)
  - Founding Members are our first 100 yearly members: the Founder role on Discord for good, their name in the credits and their price locked for as long as they stay (the first 25 joined before this rule)
- **[Studio](https://sculptforge.app/studios.html?utm_campaign=github#membership)** (a personal quote for the whole studio, any number of artists; [get in touch](https://sculptforge.app/studios.html?utm_campaign=github#membership)): your own isolated build with your assets built in, a pinned version with security fixes, an offline signed installer, support and a private channel.

<!-- Studio members' logos go here. -->

## Get involved

SculptForge is free for everyone. Here is how to help shape it:

- **[Members](https://sculptforge.app/community#members)** get requests built first and their name in the credits
- **[Creators](https://sculptforge.app/community#creators)** get a free kit and a feature on our YouTube channel
- **[Referrals](https://sculptforge.app/community#referrals)**: share your link, earn 20% of a new member's first 12 months
- **[Ideas](https://sculptforge.app/community#ideas)** go in a public queue, whoever asks

Everything in one place: [sculptforge.app/community](https://sculptforge.app/community).

## Contributing

Contributions are welcome: bug reports, brushes, docs and code. Read [CONTRIBUTING.md](CONTRIBUTING.md) (outside pull requests need a one-time
[Contributor Licence Agreement](docs/CLA.md) comment)
and the [Code of Conduct](CODE_OF_CONDUCT.md). For questions, tips and showing your work, join the
[SculptForge Discord](https://discord.gg/gWrYkEmQhH); bugs and feature requests go to [GitHub issues](https://github.com/islandmed/SculptForge/issues). Please report security issues privately (see
[SECURITY.md](SECURITY.md)).

## License

Copyright © 2026 The SculptForge contributors.

SculptForge is free software, licensed under the [GNU General Public License v3.0 or later](LICENSE), with the
[SculptForge Scripting Exception](LICENSE-EXCEPTION.md): scripts, add-ons and tools that use SculptForge only through
its Python API, command line, MCP server or plug-in SDK can be under any licence. You own everything you make with
it; the GPL covers the program, not your models. Third-party components and their
licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

<sub>SculptForge is an independent project and is not affiliated with or endorsed by Epic Games,
Autodesk, Pixar, the Khronos Group, Hugging Face, Tencent, Microsoft, Stability AI, Anthropic, fal or Meshy.
Unreal and Unreal Engine are trademarks of Epic Games, Inc. FBX is a trademark
of Autodesk, Inc. glTF is a trademark of the Khronos Group Inc. Other names are trademarks of their respective
owners.</sub>
