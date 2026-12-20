#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The home page says the newest release's news once (the announcement bar), however the generator runs.

    tools/guide/home_news_test.py

Checks the committed website/index.html and a synthetic page built from the generator's own functions: the newest
tagline appears at most once, the hero's news line is empty, the What's new lede carries no tagline, and
two-key shortcuts are not named on the home cards. README.md's "New in" line links a page the site has (.html, 0.16.14
linked a .md: a 404) and keeps a name's capital (Eevee), lower-casing only an ordinary first word.
"""
import importlib.util
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("build_site", HERE / "build_site.py")
bs = importlib.util.module_from_spec(spec)
sys.modules["build_site"] = bs
spec.loader.exec_module(bs)


def plain(s):
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", "", s)).lower()


def count(page_html, tagline):
    return plain(page_html).count(plain(bs.inline(tagline.rstrip("."), [])))


def check_page(page_html, wn, label, problems):
    # The release the page announces: its bar's version (a beta leaves the home page on the stable release, so not
    # necessarily the newest one in whats-new.md).
    m = re.search(r'class="news-bar" data-version="([^"]+)"', page_html)
    v = next((x for x in wn.versions if m and x["version"] == m.group(1)), None)
    if not v or not v["tagline"]:
        problems.append(f"{label}: no announcement bar for a release with a tagline")
        return
    tag = v["tagline"]
    n = count(page_html, tag)
    if n > 1:
        problems.append(f"{label}: the tagline of {v['version']} appears {n} times ('{tag}')")
    hero = re.search(r"<!-- hero-news:start -->(.*?)<!-- hero-news:end -->", page_html, re.S)
    if hero and hero.group(1).strip():
        problems.append(f"{label}: the hero still carries a news line: {hero.group(1).strip()[:80]}")
    lede = re.search(r'<p class="section-lede">(.*?)</p>\s*<div class="wn-home">', page_html, re.S)
    if lede and tag.rstrip(".")[:20].lower() in plain(lede.group(1)):
        problems.append(f"{label}: the What's new lede repeats the tagline")
    home = re.search(r"<!-- whats-new:start.*?<!-- whats-new:end -->", page_html, re.S)
    if home and re.search(r"two[- ]keys?\b|keys? in a row", plain(home.group(0))):
        problems.append(f"{label}: the What's new cards name two-key shortcuts")


SAMPLE = """# What's new

## Version 2.0.0

```features
date: 2026-01-02
tagline: Fast orbit, plus exact mirroring and cleaner cuts.
highlight: Fast orbit: a slower turn
highlight: Two-key shortcuts: A then S
```

- **Fast orbit** in Preferences.

## Version 1.9.0

```features
date: 2026-01-01
tagline: Reference images; two-key shortcuts; a start-up fix.
highlight: Reference images: pictures in the view
highlight: Two-key shortcuts: bind two keys in a row
```

- **Reference images** in the view.
"""

PAGE = """<body>
    <!-- news-hero:start -->
    <aside class="news-bar" data-version="1.9.0"><span class="news-bar-text">Reference images</span></aside>
    <!-- news-hero:end -->
          <!-- hero-news:start -->
          <p class="hero-news" data-version="1.9.0">New in 1.9.0: reference images.</p>
          <!-- hero-news:end -->
        <!-- whats-new:start (x) -->
        <p class="section-lede">old</p>
        <!-- whats-new:end -->
</body>"""


def check_readme(problems):
    """readme_news on one version per case: tagline, card action or link, what the line must say and link."""
    site = "https://sculptforge.app/guide/"
    real_version, bs.project_version = bs.project_version, lambda: "2.0.0"
    cases = [
        ("Eevee renders from the File menu.", "action: guide:render-bridge.md", "Eevee renders", site + "render-bridge.html"),
        ("Every shelf folds away.", "action: guide:interface.md#the-shelves", "every shelf", site + "interface.html#the-shelves"),
        ("USD files stay in step.", "", "USD files", site + "whats-new.html#"),
        ("Android: panels stay clear.", "action: guide:welcome.md\nlink: https://example.org/a.md", "Android: panels", '"https://example.org/a.md"'),
    ]
    for tagline, extra, words, href in cases:
        card = f"\ntitle: Card\nline: Words.\n{extra}" if extra else ""
        wn = bs.WhatsNewPage(bs.WHATS_NEW, "# What's new\n\n## Version 2.0.0\n\n```features\ndate: 2026-01-02\n"
                             f"tagline: {tagline}{card}\n```\n\n"
                             "- Now every Part renders with `backend=eevee` ([how](render-eevee.md)).\n")
        line = bs.readme_news(wn)
        if f"</strong> {words}" not in line or href not in line:
            problems.append(f"README line for '{tagline}': wanted '{words}' and {href}, got {line.strip()}")
    bs.project_version = real_version
    readme = (HERE.parent.parent / "README.md").read_text(encoding="utf-8")
    m = bs.README_NEWS.search(readme)
    if m and re.search(r'href="https://sculptforge\.app/guide/[^"]*\.md', m.group(0)):
        problems.append(f"README.md: the New in line links a .md page, which the site doesn't have: {m.group(0).strip()}")


def main():
    problems = []
    check_readme(problems)
    index = (HERE.parent.parent / "website" / "index.html").read_text(encoding="utf-8")
    real = bs.WhatsNewPage(bs.WHATS_NEW, (bs.SRC / bs.WHATS_NEW).read_text(encoding="utf-8"))
    check_page(index, real, "website/index.html", problems)

    bs.project_version = lambda: "2.0.0"
    wn = bs.WhatsNewPage(bs.WHATS_NEW, SAMPLE)
    a = PAGE.index("\n", PAGE.index(bs.HOME_START)) + 1
    b = PAGE.index(bs.HOME_END)
    built = bs.write_news_hero(PAGE[:a] + bs.home_whats_new(wn) + "\n        " + PAGE[b:], wn)
    check_page(built, wn, "synthetic page", problems)
    if bs.inline(wn.versions[0]["tagline"].rstrip("."), []) not in built:
        problems.append("synthetic page: the bar lost the newest tagline")
    if bs.write_news_hero(built, wn) != built:
        problems.append("synthetic page: a second build changed it")
    for p in problems:
        print(p, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
