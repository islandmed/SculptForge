#!/usr/bin/env python3
"""Checks website/data/tutorials.json (the rows behind tutorials.html): python3 -I tools/brand/check_tutorials.py

Every row needs its fields, https links, a thumb and guide page that exist, and an approval date. A row is only
public with a matching approval note in the intake file (~/Work/.sf/tutorials/intake.tsv, outside the repo):
pass --intake PATH to also check that every row's id has a line there.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SITE = ROOT / "website"
FIELDS = {"id", "kind", "title", "learn", "tag", "by", "by_link", "video", "thumb", "guide", "length", "version", "approved"}
REQUIRED = ("id", "kind", "title", "learn", "tag", "by", "video", "guide", "approved")


def check(rows, intake_ids=None):
    bad, seen = [], set()
    for i, t in enumerate(rows):
        where = f"row {i} ({t.get('id', '?')})"
        for k in REQUIRED:
            if not str(t.get(k, "")).strip():
                bad.append(f"{where}: missing {k}")
        for k in t:
            if k not in FIELDS:
                bad.append(f"{where}: unknown field {k}")
        if not re.fullmatch(r"[a-z0-9-]+", t.get("id", "")):
            bad.append(f"{where}: id must be a-z0-9-")
        if t.get("id") in seen:
            bad.append(f"{where}: duplicate id")
        seen.add(t.get("id"))
        if t.get("kind") not in ("team", "artist"):
            bad.append(f"{where}: kind must be team or artist")
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", t.get("approved", "")):
            bad.append(f"{where}: approved must be a date (YYYY-MM-DD)")
        for k in ("video", "by_link"):
            if t.get(k) and not t[k].startswith("https://"):
                bad.append(f"{where}: {k} must be an https link")
        if len(t.get("learn", "")) > 140 or "\n" in t.get("learn", ""):
            bad.append(f"{where}: learn is one line, 140 characters at most")
        for k in ("thumb", "guide"):
            if ".." in t.get(k, "") or t.get(k, "").startswith("/") or "\\" in t.get(k, ""):
                bad.append(f"{where}: {k} must be a plain file name (no '..', no leading '/')")
        if t.get("thumb") and not (SITE / "media" / t["thumb"]).is_file():
            bad.append(f"{where}: website/media/{t['thumb']} does not exist")
        g = t.get("guide", "")
        if g and not (SITE / "guide" / g.split("#")[0]).is_file():
            bad.append(f"{where}: website/guide/{g.split('#')[0]} does not exist")
        if intake_ids is not None and t.get("id") not in intake_ids:
            bad.append(f"{where}: no approval note for this id in the intake file")
    return bad


def main():
    rows = json.loads((SITE / "data" / "tutorials.json").read_text(encoding="utf-8")).get("tutorials", [])
    ids = None
    if "--intake" in sys.argv:
        p = Path(sys.argv[sys.argv.index("--intake") + 1]).expanduser()
        ids = {ln.split("\t")[0].strip() for ln in p.read_text(encoding="utf-8").splitlines() if ln.strip() and not ln.startswith("#")}
    bad = check(rows, ids)
    for b in bad:
        print("check_tutorials:", b)
    if not bad:
        print(f"check_tutorials: {len(rows)} rows ok")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
