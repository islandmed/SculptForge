# Note fragments

Every branch that changes something users notice adds **one file here**, `changes/<branch>.md` (e.g.
`changes/fix-wacom-hotplug.md`), instead of editing `CHANGELOG.md` and `docs/guide/whats-new.md`. Two branches
never touch the same file, so release notes never conflict. `scripts/release.sh X.Y.Z` (step bump) runs
`tools/release/assemble_notes.py X.Y.Z --apply`: the entries go into CHANGELOG `[Unreleased]` and What's New
`Version X.Y.Z`, and the fragments are deleted in the release commit.

```markdown
---
whats_new: **Gizmo size**: **Draw > Camera > Gizmo size** sets Small, Medium or Large.
highlight: Corner axes in three sizes
tour: none (a setting, no slide)
added: **Gizmo size** (Draw > Camera): the corner axes come in Small, Medium (as before, the default) and Large,
  on top of the UI scale. Saved in the preferences.
testers:
  - Windows at 150% scaling: Draw > Camera > Gizmo size > Large; click each axis end, the view snaps to that side.
  - Any OS: restart; the size is kept.
---
Anything after the front matter is for reviewers and is not copied anywhere.
```

| key | goes to | |
|---|---|---|
| `whats_new` | a bullet in the guide's What's New (the app shows it) | what users get, plain words, menu paths in bold |
| `highlight` | the version's feature block and the update feed | optional; 3-5 per release in all, one short line. No highlight = leave the line out: `highlight: none` is refused (it would print "none") |
| `added` `changed` `fixed` `removed` `security` (`deprecated`) | `CHANGELOG.md` `[Unreleased]`, that section | the full entry, issue numbers and credits |
| `testers` | the #testers checklist (`assemble_notes.py X.Y.Z --testers`) | what to try, where, what "good" looks like |
| `member_request` | `true`: the What's New bullets end *Requested by a member*, the highlights "(requested by a member)" | a change a member asked for (Member Requests); `assemble_notes.py X.Y.Z --member-requests` counts them for latest.json's `support.member_requests_this_release` |
| `member_credit` | the member's @handle (or short name) beside that tag | **only if the member opted in to being credited**; never otherwise. Accepted and kept for the maintainers; the notes tool prints no names, public text stays generic |
| `tour` | the quick tour slide it changes | **required with `whats_new` or `highlight`:** a slide id from `tools/release/tour_slides.txt` (`remesh`, `masking`, `texturing`...; you edit that slide in `src/app/QuickTour.cpp` and `docs/guide/quick-tour.md` in the same branch) or `none (reason)`. `ctest -R tour_check` and the release preflight refuse a note without it and print the slide names |
| `queue` | the idea this change ships | **for a feature someone asked for:** the queue row it finishes, as a Discord post id (the number at the end of the idea's link) or `#137` for a GitHub issue, nothing else: the release prints it as `<!-- queue: ... -->` on the first added/changed/fixed entry of the public CHANGELOG, so never a name or a title (the parser refuses those). The release's ship-sync step moves that idea to Shipped (queue page, Discord post). No token and no `#N` = a person has to move it by hand |
| `open` | the action id the `whats_new` bullet's **Open <name>** link opens (`view.silhouette`): the bullet ends with `<!--open:ID-->`, and What's New shows a small **Open <name>** link that opens the palette holding the control and outlines it (Search help's Show me) | **optional, one per note**, goes with that note's first `whats_new` line. An id that no longer exists, or that has no palette, leaves the bullet as plain text (never an error). Find ids in `src/app/Input.cpp`, `Palettes.cpp` (the `ID` of an action) or the app's Preferences > Hotkeys |
| `no test` | why this `src/` change ships without a test | **only when the branch changes `src/` and nothing under `tests/`** (ready.sh refuses otherwise): one line, at least 10 characters of why ("covered by the nightly bench", "string table only"). Never printed; the release ignores it |

Every key may repeat. A value continues on the next lines indented by two spaces; each `testers` item starts with
`  - `. The version's tagline and feature cards (title, line, image, Try it) stay hand-written in the ```features block of
`docs/guide/whats-new.md` (release.sh stops if the version has no tagline).
A change that fixes only part of an issue names it as `part of #N` (`fixed: ... (part of #244)`): the release's issue sweep then asks the reporter
nothing and leaves the issue open. A plain `#N` means the release fixes it, and the reporter is asked to confirm.
`ctest -R release_notes` checks that every fragment parses, and that a note with `whats_new` or `highlight` also has an
`added`/`changed`/`fixed`/`removed`/`security` entry (the CHANGELOG must name what What's New and the launch kit announce).
