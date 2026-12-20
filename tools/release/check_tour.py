#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The quick tour (Help > Quick tour) stays current: nothing users notice ships without the tour being asked.

A changes/<branch>.md that has a whats_new or highlight line (something users notice) needs a `tour:` line:

    tour: texturing                      the slide it changes (ids below); edit that slide in src/app/QuickTour.cpp and its
                                         chapter in docs/guide/quick-tour.md in the same branch
    tour: none (a fix to what it already said)    no slide: the reason in brackets, a few words

The slide ids are the first field of tools/release/tour_slides.txt (id, a tab, the slide's title). The same check keeps that
list, the slides in src/app/QuickTour.cpp and the `##` headings of docs/guide/quick-tour.md in step, so a slide added or
renamed in one place cannot be forgotten in the others.

  python3 tools/release/check_tour.py          exit 1 names every note without a valid tour: line (and says which slides exist)
                                               and every place the slide list differs (ctest tour_check; release.sh preflight)
  python3 tools/release/check_tour.py --self-test
"""
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SLIDES = ROOT / "tools" / "release" / "tour_slides.txt"
CPP = ROOT / "src" / "app" / "QuickTour.cpp"
GUIDE = ROOT / "docs" / "guide" / "quick-tour.md"
CLOSING = "membership"  # the last slide (about memberships): never what a change touches, so it has no id to name
CLOSING_HEADING = "SculptForge stays free"
TELLS_USERS = ("whats_new", "highlight")


def slide_list(path=SLIDES):
    """[(id, title)] from tour_slides.txt (lines `id<TAB>title`, # comments)."""
    out = []
    for n, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), start=1):
        if not line.strip() or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) != 2 or not re.fullmatch(r"[a-z]+", parts[0]) or not parts[1].strip():
            raise SystemExit(f"{path}:{n}: expected 'id<TAB>title' (id: lowercase letters)")
        out.append((parts[0], parts[1].strip()))
    return out


def cpp_slides(path=CPP):
    """[(id, title)] of kSlides in QuickTour.cpp, the closing membership slide left out."""
    text = Path(path).read_text(encoding="utf-8")
    found = re.findall(r'^\s*\{"([a-z]+)", "([^"]+)", "images/', text, re.M)
    return [(i, t) for i, t in found if i != CLOSING]


def guide_headings(path=GUIDE):
    """The `## ` headings of the quick tour chapter, in order."""
    text = Path(path).read_text(encoding="utf-8")
    return re.findall(r"^## (.+?)\s*$", text, re.M)


def lists_differ(listed, cpp, headings):
    """Problems between the three places that hold the slide list."""
    problems = []
    if listed != cpp:
        a, b = [i for i, _ in listed], [i for i, _ in cpp]
        problems.append(f"tools/release/tour_slides.txt and src/app/QuickTour.cpp name different slides: {a} vs {b}"
                        if a != b else
                        "tools/release/tour_slides.txt and src/app/QuickTour.cpp use different titles: " +
                        ", ".join(f"'{x[1]}' vs '{y[1]}'" for x, y in zip(listed, cpp) if x != y))
    want = [t for _, t in cpp] + [CLOSING_HEADING]
    got = [h for h in headings if h in want]
    if got != want:
        missing = [t for t in want if t not in headings]
        problems.append("docs/guide/quick-tour.md has no `## <slide title>` heading for: " + ", ".join(missing)
                        if missing else "docs/guide/quick-tour.md lists the slides in another order than src/app/QuickTour.cpp")
    return problems


def tour_problem(values, ids):
    """Why a note's tour: lines are not valid, or '' when they are."""
    if not values:
        return "no `tour:` line"
    for v in values:
        m = re.fullmatch(r"none \((.{3,})\)", v)
        if m:
            continue
        first = re.split(r"[\s:]", v, maxsplit=1)[0]
        if first not in ids:
            return f"`tour: {v}` names no slide (use one of {', '.join(sorted(ids))}, or `none (reason)`)"
    return ""


def note_problems(root, ids):
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import assemble_notes as an  # (the fragment parser: one format, one place)

    out = []
    for path, frag in an.fragments(root):
        if not any(frag.get(k) for k in TELLS_USERS):
            continue
        why = tour_problem(frag.get("tour", []), ids)
        if why:
            out.append(f"changes/{path.name}: {why}")
    return out


def check(root=ROOT):
    root = Path(root)
    problems = []
    parts = [root / "tools/release/tour_slides.txt", root / "src/app/QuickTour.cpp", root / "docs/guide/quick-tour.md"]
    if all(p.exists() for p in parts):  # (the release script's test repository is a cut-down copy without the app sources)
        problems += lists_differ(slide_list(parts[0]), cpp_slides(parts[1]), guide_headings(parts[2]))
    if parts[0].exists():
        problems += note_problems(root, {i for i, _ in slide_list(parts[0])})
    return problems


def self_test():
    ids = {"remesh", "texturing"}
    assert tour_problem([], ids) == "no `tour:` line"
    assert tour_problem(["texturing"], ids) == ""
    assert tour_problem(["texturing: 16K sizes"], ids) == ""
    assert tour_problem(["none (a fix to what it said)"], ids) == ""
    assert "names no slide" in tour_problem(["membership"], ids)
    assert "names no slide" in tour_problem(["none"], ids)
    assert "names no slide" in tour_problem(["none ()"], ids)
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        for sub in ("tools/release", "src/app", "docs/guide", "changes"):
            (root / sub).mkdir(parents=True)
        (root / "tools/release/tour_slides.txt").write_text("# c\nremesh\tVoxel and Quad Remesh\ntexturing\tBaking\n")
        (root / "src/app/QuickTour.cpp").write_text(
            '    {"remesh", "Voxel and Quad Remesh", "images/a.jpg",\n    {"texturing", "Baking", "images/b.jpg",\n'
            '    {"membership", "SculptForge stays free", "images/c.jpg",\n')
        (root / "docs/guide/quick-tour.md").write_text("# T\n\n## Voxel and Quad Remesh\n\n## Baking\n\n## SculptForge stays free\n")
        assert check(root) == [], check(root)
        (root / "changes/a.md").write_text("---\nwhats_new: **X**: y.\nadded: x\n---\n")
        assert check(root) == ["changes/a.md: no `tour:` line"], check(root)
        (root / "changes/a.md").write_text("---\nwhats_new: **X**: y.\nadded: x\ntour: texturing\n---\n")
        assert check(root) == []
        (root / "changes/b.md").write_text("---\nfixed: a crash on exit\n---\n")  # nothing users notice: no tour line needed
        assert check(root) == []
        (root / "docs/guide/quick-tour.md").write_text("# T\n\n## Baking\n\n## Voxel and Quad Remesh\n\n## SculptForge stays free\n")
        assert "another order" in check(root)[0], check(root)
        (root / "docs/guide/quick-tour.md").write_text("# T\n\n## Voxel and Quad Remesh\n\n## SculptForge stays free\n")
        assert "no `## <slide title>` heading for: Baking" in check(root)[0], check(root)
        (root / "tools/release/tour_slides.txt").write_text("remesh\tVoxel and Quad Remesh\n")
        assert "different slides" in check(root)[0], check(root)
    print("check_tour: self-test ok")


def main():
    if "--self-test" in sys.argv[1:]:
        return self_test()
    problems = check()
    if problems:
        print("The quick tour (Help > Quick tour) is out of step:")
        for p in problems:
            print("  " + p)
        print("Edit the slide in src/app/QuickTour.cpp and docs/guide/quick-tour.md, then give the note `tour: <slide id>`, or "
              "`tour: none (reason)` when no slide is meant to change (docs/releasing.md, \"The quick tour\").")
        sys.exit(1)
    print("check_tour: ok")


if __name__ == "__main__":
    main()
