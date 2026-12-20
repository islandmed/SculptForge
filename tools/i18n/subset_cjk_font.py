#!/usr/bin/env python3
"""Writes the four CJK UI fonts, Noto Sans CJK (SIL OFL) cut down to the characters each table uses (its fragments,
src/app/i18n/<lang>/*.inc) plus CJK punctuation, so the binary carries a few hundred KB, not 16 MB:
  assets/fonts/NotoSansTC-UI.otf  Noto Sans CJK TC, for src/app/i18n/zh-TW (Taiwan glyph shapes)
  assets/fonts/NotoSansSC-UI.otf  Noto Sans CJK SC, for src/app/i18n/zh-CN (mainland glyph shapes)
  assets/fonts/NotoSansJP-UI.otf  Noto Sans CJK JP, for src/app/i18n/ja (Japanese glyph shapes: kana + kanji)
  assets/fonts/NotoSansKR-UI.otf  Noto Sans CJK KR, for src/app/i18n/ko (Hangul syllables)

Run it after changing a table; the test i18n_cjk_table_fits_the_font lists what a font is missing.

  subset_cjk_font.py [--source NotoSansCJK-Regular.ttc]   (default: the Linux noto-fonts-cjk package's file)
Needs fontTools (pip install fonttools).
"""
import argparse
import re
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTCollection

ROOT = Path(__file__).resolve().parent.parent.parent
# (face in the collection, table fragments' folder, output, the language's own name: the Preferences button, I18n.cpp languageName)
FONTS = [
    ("Noto Sans CJK TC", "src/app/i18n/zh-TW", "assets/fonts/NotoSansTC-UI.otf", "繁體中文"),
    ("Noto Sans CJK SC", "src/app/i18n/zh-CN", "assets/fonts/NotoSansSC-UI.otf", "简体中文"),
    ("Noto Sans CJK JP", "src/app/i18n/ja", "assets/fonts/NotoSansJP-UI.otf", "日本語"),
    ("Noto Sans CJK KR", "src/app/i18n/ko", "assets/fonts/NotoSansKR-UI.otf", "한국어"),
]
# Always kept: CJK and full-width punctuation the translations (and future edits) reach for.
PUNCTUATION = "，。、：；！？（）「」『』《》〈〉【】－～…·—％／＋〜・ー"


def table_characters(table, name):
    text = "".join(p.read_text(encoding="utf-8") for p in sorted((ROOT / table).glob("*.inc")))
    chars = set()
    for literal in re.findall(r'"((?:[^"\\]|\\.)*)"', text):
        chars.update(c for c in literal if ord(c) > 0xFF)
    return chars | set(PUNCTUATION) | set(name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", default="/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc")
    ap.add_argument("--only", help="write only the font whose file name contains this (e.g. JP)")
    args = ap.parse_args()
    for face, table, out, name in FONTS:
        if args.only and args.only not in out:
            continue
        write_subset(args.source, face, table_characters(table, name), ROOT / out)


def write_subset(source, face, chars, out):
    collection = TTCollection(source)  # read again per face: subsetting changes the shared tables
    font = next((f for f in collection.fonts if f["name"].getDebugName(4) == face), None)
    if font is None:
        raise SystemExit(f"{source}: no '{face}' face")
    chars = sorted(chars)
    cmap = font.getBestCmap()
    missing = [c for c in chars if ord(c) not in cmap]
    if missing:
        raise SystemExit("not in the source font: " + "".join(missing))
    options = subset.Options()
    options.layout_features = []  # ImGui draws glyph by glyph: no shaping tables
    options.hinting = False
    options.name_IDs = ["*"]  # keep the copyright and OFL notice
    options.notdef_outline = True
    sub = subset.Subsetter(options)
    sub.populate(unicodes=[ord(c) for c in chars])
    sub.subset(font)
    font.flavor = None
    font.recalcTimestamp = False  # keep head.modified from the source: a regen is byte-identical unless the glyph set changed (retro 18)
    font.save(out)
    print(f"{out.relative_to(ROOT)}: {len(chars)} characters, {out.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
