#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The website's landing pages in the visitor's language: website/<lang>/<page>.html.

    tools/brand/site_i18n.py             write the translated pages (and the language blocks in the English ones)
    tools/brand/site_i18n.py --check     name missing / unused strings; fail on a bad string or an out-of-date page
    tools/brand/site_i18n.py --extract   print the English strings as JSON (what a string file has to hold)

The English pages are the source. tools/brand/site_i18n/<lang>.json maps an English string to its translation; inline
markup is written as <1>...</1> (a link, bold) or <2/> (a line break, an icon), version numbers as {v}. A string that
is missing or changed shows in English and --check names it, so English edits never drift silently. Edit the English
page or a string file, run this, commit both. The site deploy runs it again (build_site.py --supporters), so a release
that rewrites the home page also reaches the translated ones.
"""
import argparse
import collections
import html
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
WEB = ROOT / "website"
STRINGS = pathlib.Path(__file__).resolve().parent / "site_i18n"
SITE = "https://sculptforge.app/"
PAGES = ["index.html", "why.html", "community.html", "ai.html", "support.html"]
# code, the language's own name, short label for narrow screens
LANGS = [("en", "English", "EN"), ("de", "Deutsch", "DE"), ("es", "Español", "ES"), ("fr", "Français", "FR"),
         ("it", "Italiano", "IT"), ("pt-BR", "Português (Brasil)", "PT"), ("ja", "日本語", "JA"), ("ko", "한국어", "KO"),
         ("ru", "Русский", "RU"), ("zh-Hans", "简体中文", "简"), ("zh-Hant", "繁體中文", "繁")]
TRANSLATED = [c for c, _, _ in LANGS[1:]]
LANGUAGE_WORD = {"en": "Language", "de": "Sprache", "es": "Idioma", "fr": "Langue", "it": "Lingua",
                 "pt-BR": "Idioma", "ja": "言語", "ko": "언어", "ru": "Язык", "zh-Hans": "语言", "zh-Hant": "語言"}
OG_LOCALE = {"de": "de_DE", "es": "es_ES", "fr": "fr_FR", "it": "it_IT", "pt-BR": "pt_BR", "ja": "ja_JP",
             "ko": "ko_KR", "ru": "ru_RU", "zh-Hans": "zh_CN", "zh-Hant": "zh_TW"}

INLINE = {"a", "strong", "em", "b", "i", "u", "code", "br", "span", "small", "kbd", "sup", "sub", "abbr", "mark", "wbr", "img", "svg"}
VOID = {"area", "base", "br", "col", "embed", "hr", "img", "input", "link", "meta", "source", "track", "wbr"}
RAW = {"script", "style", "svg", "pre", "textarea"}
ATTRS = ("alt", "title", "aria-label", "placeholder", "data-label", "data-title")
METAS = ("description", "og:title", "og:description", "twitter:title", "twitter:description")
_ATTRS = r'(?:[^>"\']|"[^"]*"|\'[^\']*\')*'
TOKEN = re.compile(r"<!--.*?-->|<![^>]*>|<(script|style|svg|pre|textarea)\b" + _ATTRS + r">.*?</\1>|</?[a-zA-Z]" + _ATTRS + r">|[^<]+|<", re.S)
VERSION = re.compile(r"\b\d+\.\d+\.\d+\b")
HOLE = re.compile(r"(</?\d+/?>)")
SCRIPT_STRING = re.compile(r"""\bsft\(\s*("(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')""")
WS = re.compile(r"[ \t\r\n]+")


class Node:
    def __init__(self, kind, src="", name="", attrs=None):
        self.kind, self.src, self.name, self.attrs = kind, src, name, attrs or {}
        self.children, self.end = [], ""

    def source(self):
        return self.src + "".join(c.source() for c in self.children) + self.end


def attrs_of(tag):
    body = re.sub(r"^<[a-zA-Z][\w:-]*", "", tag.rstrip("/> \n"))
    return {m.group(1).lower(): html.unescape(m.group(2) or m.group(3) or "")
            for m in re.finditer(r"""([^\s=/>"']+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|[^\s>]+))?""", body)}


def parse(text):
    root = Node("el", name="#root")
    stack = [root]
    for m in TOKEN.finditer(text):
        t = m.group(0)
        if m.group(1):
            open_tag = re.match(r"<\w+" + _ATTRS + ">", t).group(0)
            stack[-1].children.append(Node("raw", t, m.group(1).lower(), attrs_of(open_tag)))
        elif t.startswith("<!"):
            stack[-1].children.append(Node("comment", t))
        elif t.startswith("</"):
            name = re.match(r"</([\w:-]+)", t).group(1).lower()
            for i in range(len(stack) - 1, 0, -1):
                if stack[i].name == name:
                    stack[i].end = t
                    del stack[i:]
                    break
            else:
                stack[-1].children.append(Node("comment", t))
        elif len(t) > 1 and t.startswith("<"):
            name = re.match(r"<([\w:-]+)", t).group(1).lower()
            node = Node("el", t, name, attrs_of(t))
            stack[-1].children.append(node)
            if name not in VOID and not t.endswith("/>"):
                stack.append(node)
        else:
            stack[-1].children.append(Node("text", t))
    return root


def kept_as_is(node):
    """Never translated: code and art, members' exact quotes, text already marked as another language."""
    return (node.kind == "raw" or node.attrs.get("translate") == "no" or "data-testimonials" in node.attrs
            or node.attrs.get("lang", "en") != "en")


def is_inline(node):
    if node.kind != "el":
        return node.kind != "raw" or node.name in INLINE
    return node.name in INLINE and all(is_inline(c) for c in node.children)


class Renderer:
    """One page in one language. table None = only collect the English keys."""

    def __init__(self, table):
        self.table = table
        self.keys, self.missing, self.problems = [], [], []

    def lookup(self, key):
        self.keys.append(key)
        if self.table is None:
            return None
        if key not in self.table:
            self.missing.append(key)
            return None
        return self.table[key]

    def text(self, english):
        """A plain string (an attribute, a script string): (translation or English, found)."""
        versions = VERSION.findall(english)
        key = VERSION.sub("{v}", WS.sub(" ", english).strip())
        if not any(c.isalpha() for c in key.replace("{v}", "")):
            return english, True
        tr = self.lookup(key)
        if tr is None:
            return english, False
        for v in versions:
            tr = tr.replace("{v}", v, 1)
        return tr, True

    def start_tag(self, node):
        tag = node.src
        names = [a for a in ATTRS if node.attrs.get(a)]
        if node.name == "meta" and (node.attrs.get("name") in METAS or node.attrs.get("property") in METAS):
            names.append("content")
        for a in names:
            new, found = self.text(node.attrs[a])
            if found and new != node.attrs[a]:
                tag = re.sub(r'(\s' + re.escape(a) + r'=)"[^"]*"', lambda m: m.group(1) + '"' + html.escape(new) + '"', tag, count=1)
        return tag

    def element(self, node):
        if node.kind != "el" or kept_as_is(node):
            return node.source()
        tag = self.start_tag(node)
        body, english = self.children(node.children)
        if english and node.name != "#root" and " lang=" not in tag:
            tag = re.sub(r"(/?>)$", r' lang="en"\1', tag)
        return tag + body + node.end

    def children(self, nodes):
        """(markup, whether a string directly here stayed English)"""
        out, run, english = [], [], False
        for n in nodes + [None]:
            if n is not None and (n.kind in ("text", "comment") or is_inline(n)):
                run.append(n)
                continue
            if run:
                markup, fell = self.run(run)
                out.append(markup)
                english |= fell
                run = []
            if n is not None:
                out.append(self.element(n))
        return "".join(out), english

    def run(self, nodes):
        def blank(n):
            return n.kind == "comment" or (n.kind == "text" and not n.src.strip(" \t\r\n"))

        a, b = 0, len(nodes)
        while a < b and blank(nodes[a]):
            a += 1
        while b > a and blank(nodes[b - 1]):
            b -= 1
        lead = "".join(n.source() for n in nodes[:a])
        tail = "".join(n.source() for n in nodes[b:])
        core = nodes[a:b]
        if not any(n.kind == "text" and n.src.strip(" \t\r\n") for n in core):  # only elements: each is its own string
            return lead + "".join(n.source() if blank(n) else self.element(n) for n in core) + tail, False
        holes = []
        encoded = self.encode(core, holes)
        lead += re.match(r"[ \t\r\n]*", core[0].src if core[0].kind == "text" else "").group(0)
        if core[-1].kind == "text":
            tail = core[-1].src[len(core[-1].src.rstrip(" \t\r\n")):] + tail
        versions = VERSION.findall(encoded)
        key = VERSION.sub("{v}", WS.sub(" ", encoded).strip(" "))
        original = "".join(n.source() for n in core).strip(" \t\r\n")
        if not any(c.isalpha() for c in HOLE.sub("", key).replace("{v}", "")):
            return lead + original + tail, False
        tr = self.lookup(key)
        if tr is None:
            return lead + original + tail, self.table is not None
        for v in versions:
            tr = tr.replace("{v}", v, 1)
        return lead + self.decode(tr, key, holes) + tail, False

    def encode(self, nodes, holes):
        out = []
        for n in nodes:
            if n.kind == "text":
                out.append(WS.sub(" ", html.unescape(n.src)))
                continue
            i = len(holes) + 1
            if n.kind != "el" or kept_as_is(n) or n.name in VOID:
                holes.append((n, False))
                out.append(f"<{i}/>")
            else:
                holes.append((n, True))
                out.append(f"<{i}>" + self.encode(n.children, holes) + f"</{i}>")
        return "".join(out)

    def decode(self, tr, key, holes):
        out = []
        for part in HOLE.split(tr):
            m = re.fullmatch(r"<(/?)(\d+)(/?)>", part)
            if not m:
                out.append(html.escape(part, quote=False))
                continue
            node, paired = holes[int(m.group(2)) - 1]
            if not paired:
                out.append(self.start_tag(node) if node.kind == "el" and not kept_as_is(node) else node.source())
            else:
                out.append(node.end if m.group(1) else self.start_tag(node))
        return "".join(out)


def bad_string(code, key, tr):
    """Why a translation cannot be used, or None."""
    if not isinstance(tr, str) or not tr.strip():
        return "empty"
    holes = HOLE.findall(tr)
    if collections.Counter(holes) != collections.Counter(HOLE.findall(key)):
        return "markup placeholders differ from the English"
    stack = []
    for h in holes:
        if h.startswith("</"):
            if not stack or stack.pop() != h[2:-1]:
                return "markup placeholders are not nested"
        elif not h.endswith("/>"):
            stack.append(h[1:-1])
    if stack:
        return "markup placeholders are not closed"
    if tr.count("{v}") != key.count("{v}") or sorted(re.findall(r"\{\w+\}", tr)) != sorted(re.findall(r"\{\w+\}", key)):
        return "a {name} placeholder differs"
    plain_key, plain = HOLE.sub(" ", key), HOLE.sub(" ", tr)
    digits = lambda s: re.sub(r"(?<=\d)[.,   ](?=\d)", "", s)
    for n in re.findall(r"\d+", digits(plain_key)):
        if n not in digits(plain):
            return f"the number {n} is gone"
    if plain_key.count("$") and not plain.count("$"):
        return "the price lost its currency sign"
    for brand in ("SculptForge", "Discord", "GitHub", "Blender", "Unreal", "OpenUSD", "Python"):
        if brand in plain_key and brand not in plain:
            return f"the name {brand} is gone"
    if code in ("ja", "ko", "ru", "zh-Hans", "zh-Hant"):
        # a Latin word the English does not have is a slip (or somebody else's product name)
        have = plain_key.lower()
        extra = [w for w in re.findall(r"[A-Za-z]{3,}", plain) if w.lower() not in have and w != "SculptForge"]
        if extra:
            return "Latin words the English does not have: " + ", ".join(extra[:4])
    return None


def lang_url(code, page):
    return SITE + ("" if code == "en" else code + "/") + ("" if page == "index.html" else page)


def lang_href(here, there, page):
    name = "index.html" if page == "index.html" else page
    if there == here:
        return name
    up = "" if here == "en" else "../"
    return up + (name if there == "en" else f"{there}/{name}")


def head_block(code, page, script_strings):
    alts = "".join(f'\n  <link rel="alternate" hreflang="{c}" href="{lang_url(c, page)}">' for c, _, _ in LANGS)
    alts += f'\n  <link rel="alternate" hreflang="x-default" href="{lang_url("en", page)}">'
    if code != "en":
        alts += f'\n  <meta property="og:locale" content="{OG_LOCALE[code]}">'
    target = "" if page == "index.html" else page
    words = ""
    if script_strings:
        words = "\n  <script>window.SF_T=" + json.dumps(script_strings, ensure_ascii=False).replace("</", "<\\/") + "</script>"
    # One script on every page: remembers a picked language, and sends a first visit to an English page to the
    # browser's language (query and hash kept). A /<lang>/ page (data-root) is never redirected.
    script = """
  <script>
  (function(){var d=document,h=d.documentElement,L="%s".split(" ");
  window.sft=function(s,v){var k,t=(window.SF_T&&window.SF_T[s])||s;for(k in v)t=t.split("{"+k+"}").join(v[k]);return t};
  d.addEventListener("click",function(e){var a=e.target.closest&&e.target.closest("a[data-sf-lang]"),m=d.querySelector(".lang-menu[open]");
  if(a)try{localStorage.setItem("sf-lang",a.getAttribute("data-sf-lang"))}catch(x){}if(m&&!m.contains(e.target))m.open=false;
  var b=e.target.closest&&e.target.closest(".lang-menu")&&d.querySelector(".nav.menu-open .nav-toggle");if(b)b.click()},true);
  d.addEventListener("keydown",function(e){var m=e.key==="Escape"&&d.querySelector(".lang-menu[open]");if(m){m.open=false;m.querySelector("summary").focus()}});
  try{var r=sessionStorage.getItem("sf-ref");if(r!==null){sessionStorage.removeItem("sf-ref");window.goatcounter={referrer:r}}
  if(h.dataset.root)return;
  var pick=localStorage.getItem("sf-lang"),n=navigator.languages||[navigator.language],i,c,p;
  for(i=0;!pick&&i<n.length;i++){c=String(n[i]).toLowerCase();p=c.split("-")[0];
  if(p==="zh")pick=c.indexOf("hans")<0&&/hant|-tw|-hk|-mo/.test(c)?"zh-Hant":"zh-Hans";else if(p==="pt")pick="pt-BR";else if(p==="en"||L.indexOf(p)>=0)pick=p}
  if(L.indexOf(pick)<0)return;
  sessionStorage.setItem("sf-ref",d.referrer);location.replace(pick+"/%s"+location.search+location.hash)}catch(x){}})();
  </script>""" % (" ".join(TRANSLATED), target)
    sheet = ("" if code == "en" else "../") + "i18n.css?v=1"
    return f'{alts}\n  <link rel="stylesheet" href="{sheet}">{words}{script}\n  '


def switch_block(code, page):
    own, short = next((n, s) for c, n, s in LANGS if c == code)
    items = "".join(
        f'<li><a href="{lang_href(code, c, page)}" data-sf-lang="{c}" hreflang="{c}" lang="{c}"'
        + (' aria-current="true"' if c == code else "") + f">{n}</a></li>" for c, n, _ in LANGS)
    globe = ('<svg viewBox="0 0 24 24" width="18" height="18" aria-hidden="true" focusable="false" fill="none" stroke="currentColor" '
             'stroke-width="1.7"><circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3c2.6 2.5 3.8 5.5 3.8 9S14.6 18.500 12 21c-2.6-2.5-3.8-5.5-3.8-9S9.4 5.5 12 3z"/></svg>')
    return (f'<details class="lang-menu" translate="no"><summary title="{LANGUAGE_WORD[code]}" aria-label="{LANGUAGE_WORD[code]}: {own}">{globe}'
            f'<span class="lang-name">{own}</span><span class="lang-code">{short}</span></summary><ul>{items}</ul></details>\n        ')


def footer_block(code, page):
    items = "".join(
        f'<a href="{lang_href(code, c, page)}" data-sf-lang="{c}" hreflang="{c}" lang="{c}"'
        + (' aria-current="true"' if c == code else "") + f">{n}</a>" for c, n, _ in LANGS)
    return f'<nav class="lang-row" aria-label="{LANGUAGE_WORD[code]}" translate="no">{items}</nav>\n      '


def fill(text, name, body, page):
    pat = re.compile(r"(<!-- i18n-" + name + r":start -->).*?(<!-- i18n-" + name + r":end -->)", re.S)
    if not pat.search(text):
        sys.exit(f"website/{page}: the <!-- i18n-{name}:start --> ... <!-- i18n-{name}:end --> markers are missing")
    return pat.sub(lambda m: m.group(1) + body + m.group(2), text, count=1)


def with_blocks(text, code, page, script_strings=None):
    text = fill(text, "head", head_block(code, page, script_strings), page)
    text = fill(text, "switch", switch_block(code, page), page)
    return fill(text, "footer", footer_block(code, page), page)


def relocate(url):
    """A relative URL of an English page, seen from website/<lang>/."""
    if not url or url.startswith(("#", "?", "/", "data:", "../")) or re.match(r"[a-zA-Z][\w+.-]*:", url):
        return url
    if re.split(r"[?#]", url)[0] in PAGES:
        return url
    return "../" + url


def relocate_page(text):
    def srcset(value):
        return ", ".join(" ".join([relocate(p.split()[0]), *p.split()[1:]]) for p in value.split(",") if p.strip())

    def tag(m):
        t = m.group(0)
        if "data-sf-lang" in t or 'rel="alternate"' in t or "i18n.css" in t:
            return t
        t = re.sub(r'(\s(?:href|src|poster)=")([^"]*)(")', lambda a: a.group(1) + relocate(a.group(2)) + a.group(3), t)
        t = re.sub(r'(\s(?:srcset|imagesrcset)=")([^"]*)(")', lambda a: a.group(1) + srcset(a.group(2)) + a.group(3), t)
        return re.sub(r"url\((['\"]?)([^)'\"]+)\1\)", lambda a: f"url({a.group(1)}{relocate(a.group(2))}{a.group(1)})", t)

    parts = re.split(r"(?s)(?<=<script>)(.*?)(?=</script>)|(?<=<style>)(.*?)(?=</style>)", text)
    out, script, style = [parts[0]], parts[1::3], parts[2::3]
    out[0] = re.sub(r"<[a-zA-Z]" + _ATTRS + ">", tag, parts[0])
    for js, css, rest in zip(script, style, parts[3::3]):
        if js is not None:
            out.append(js)
        else:
            out.append(re.sub(r"url\((['\"]?)([^)'\"]+)\1\)", lambda a: f"url({a.group(1)}{relocate(a.group(2))}{a.group(1)})", css))
        out.append(re.sub(r"<[a-zA-Z]" + _ATTRS + ">", tag, rest))
    return "".join(out)


def translate_page(source, code, page, table):
    r = Renderer(table)
    tree = parse(with_blocks(source, code, page))
    body = r.element(tree)
    words = {}
    for node_js in re.findall(r"(?s)<script>(.*?)</script>", source):
        for lit in SCRIPT_STRING.findall(node_js):
            english = re.sub(r"\\(.)", r"\1", lit[1:-1])
            new, found = r.text(english)
            if found and table is not None:
                words[english] = new
    if table is None:
        return "", r
    body = fill(body, "head", head_block(code, page, words), page)
    body = body.replace('<html lang="en">', f'<html lang="{code}" data-root="../">', 1)
    body = body.replace(f'<link rel="canonical" href="{lang_url("en", page)}">', f'<link rel="canonical" href="{lang_url(code, page)}">', 1)
    body = body.replace(f'<meta property="og:url" content="{lang_url("en", page)}">', f'<meta property="og:url" content="{lang_url(code, page)}">', 1)
    body = relocate_page(body)
    note = f"<!-- Generated by tools/brand/site_i18n.py from website/{page} and tools/brand/site_i18n/{code}.json: edit those, not this file. -->"
    return body.replace("<!doctype html>", "<!doctype html>\n" + note, 1), r


def tables():
    out = {}
    for code in TRANSLATED:
        f = STRINGS / f"{code}.json"
        out[code] = json.loads(f.read_text(encoding="utf-8")) if f.exists() else {}
    return out


def build():
    """{path: content} for every page the script owns, plus the report."""
    files, missing, unused, bad = {}, collections.defaultdict(dict), {}, []
    strings = tables()
    used = collections.defaultdict(set)
    good = {}
    for code, table in strings.items():
        good[code] = {}
        for key, tr in table.items():
            why = bad_string(code, key, tr)
            if why:
                bad.append(f"{code}: {why}: {key!r} -> {tr!r}")
            else:
                good[code][key] = tr
    for page in PAGES:
        source = (WEB / page).read_text(encoding="utf-8")
        files[WEB / page] = with_blocks(source, "en", page)
        for code in TRANSLATED:
            text, r = translate_page(source, code, page, good[code])
            files[WEB / code / page] = text
            used[code].update(r.keys)
            for k in r.missing:
                missing[code][k] = page
    for code, table in strings.items():
        unused[code] = [k for k in table if k not in used[code]]
    urls = [lang_url(code, page) for code in TRANSLATED for page in PAGES]
    files[WEB / "sitemap-i18n.xml"] = ('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
                                      + "".join(f"  <url><loc>{u}</loc></url>\n" for u in urls) + "</urlset>\n")
    return files, missing, unused, bad


def extract():
    keys = []
    for page in PAGES:
        _, r = translate_page((WEB / page).read_text(encoding="utf-8"), "de", page, None)
        keys += r.keys
    return list(dict.fromkeys(keys))


def sources_changed():
    """Did this branch touch what the translated pages are made from? (Unknown = yes.)"""
    paths = ["website/" + p for p in PAGES] + ["tools/brand/site_i18n.py", "tools/brand/site_i18n"]
    r = subprocess.run(["git", "diff", "--quiet", "origin/main", "--", *paths], cwd=ROOT, capture_output=True)
    return r.returncode != 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--extract", action="store_true")
    args = ap.parse_args()
    if args.extract:
        print(json.dumps(extract(), ensure_ascii=False, indent=1))
        return 0
    files, missing, unused, bad = build()
    for b in bad:
        print(f"site_i18n: bad string (shown in English): {b}", file=sys.stderr)
    for code in TRANSLATED:
        if missing[code]:
            sample = "; ".join(f"{page}: {k[:60]!r}" for k, page in list(missing[code].items())[:3])
            print(f"site_i18n: {code}: {len(missing[code])} strings show in English, e.g. {sample}")
        if unused[code]:
            print(f"site_i18n: {code}: {len(unused[code])} strings no longer used, e.g. {unused[code][0][:60]!r}")
    stale = [p for p, text in files.items() if not p.exists() or p.read_text(encoding="utf-8") != text]
    if args.check:
        if stale:
            print(f"site_i18n: {len(stale)} pages are out of date, e.g. {stale[0].relative_to(ROOT)}: run tools/brand/site_i18n.py and commit",
                  file=sys.stderr)
        # A release rewrites the home page without this script (the deploy regenerates): that must not stop other
        # site work, so an old copy fails the check only on a branch that edited what the pages are made from.
        return 1 if bad or (stale and sources_changed()) else 0
    for path in stale:
        path.parent.mkdir(exist_ok=True)
        path.write_text(files[path], encoding="utf-8")
    print(f"site_i18n: wrote {len(stale)} of {len(files)} files")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
