#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The website's public pages in the visitor's language: website/<lang>/<page>.html.

    tools/brand/site_i18n.py             write the translated pages (and the language blocks in the English ones)
    tools/brand/site_i18n.py --check     name missing / unused strings; fail on a bad string or an out-of-date page
    tools/brand/site_i18n.py --extract   print the English strings as JSON (what a string file has to hold)
    tools/brand/site_i18n.py --release X.Y.Z   fail if the home page that release writes would show English

The English pages are the source. tools/brand/site_i18n/<lang>.json maps an English string to its translation; inline
markup is written as <1>...</1> (a link, bold) or <2/> (a line break, an icon), version numbers as {v}. A string that
is missing or changed shows in English and --check names it, so English edits never drift silently. Edit the English
page or a string file, run this, commit both. The site deploy runs it again (build_site.py --supporters), so a release
that rewrites the home page also reaches the translated ones.

Every page a header, footer or menu reaches is in PAGES; the legal pages and the guide stay English. So do lists that
scripts and visitors write (LIVE_DATA): their headings and labels translate, the entries don't.
"""
import argparse
import collections
import html
import json
import pathlib
import posixpath
import re
import subprocess
import sys
import types

ROOT = pathlib.Path(__file__).resolve().parents[2]
WEB = ROOT / "website"
STRINGS = pathlib.Path(__file__).resolve().parent / "site_i18n"
SITE = "https://sculptforge.app/"
PAGES = ["index.html", "why.html", "community.html", "ai.html", "support.html", "how-its-built.html", "brushes.html",
         "tutorials.html", "studios.html", "studios/brief.html", "labs/index.html", "labs/quantum.html",
         "benchmarks/index.html", "performance/index.html", "jobs.html", "supporters.html", "press.html", "queue.html",
         "referrals.html", "vote.html", "mobile.html", "creators/index.html", "rising-star.html", "fast/index.html", "claude-3d-builds.html"]
# Served without ".html" at this address (the page's canonical link).
PRETTY = {"studios/brief.html": "studios/brief"}
# Scripts the pages share (under website/) whose sft() strings the pages that load them need.
SHARED_SCRIPTS = ["download-card.js"]
# Pages that scripts rewrite on their own (queue, vote, requests, credits, jobs), some pushing straight to main: an old
# translated copy of one of these never fails the check, and the deploy writes it again.
AUTO = {"brushes.html", "jobs.html", "queue.html", "supporters.html", "support.html", "vote.html"}


def classes(node):
    return node.attrs.get("class", "").split()


# What visitors and feeds wrote: it stays as written (marked lang="en"), the page around it is translated. Each rule is
# (element, the elements around it) -> keep it.
LIVE_DATA = {
    # idea texts in the open lists; every row of the Shipped tables
    "queue.html": lambda n, up: "idea" in classes(n) or "detail" in classes(n) or n.name == "tbody",
    # gallery cards, the app's own brush names and pictures, requested-brush titles
    "brushes.html": lambda n, up: ("brush" in classes(n) and n.name == "article") or "requests" in classes(n)
    or (any("pack-brush" in classes(a) for a in up) and n.name in ("h4", "img")),
    "jobs.html": lambda n, up: "job" in classes(n) or (n.name == "option" and bool(n.attrs.get("value"))),
}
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
# A filled-in number between two generated markers (<!-- jobs:count -->22<!-- /jobs:count -->) is one piece, never part
# of the string to translate: the count changes daily and the translation must still match.
TOKEN = re.compile(r"<!-- (?P<mark>[\w-]+:[\w-]+) -->[^<a-zA-Z]*<!-- /(?P=mark) -->|<!--.*?-->|<![^>]*>|<(?P<raw>script|style|svg|pre|textarea)\b"
                   + _ATTRS + r">.*?</(?P=raw)>|</?[a-zA-Z]" + _ATTRS + r">|[^<]+|<", re.S)
OLDER = re.compile(r"\b(Show )(\d+)( older shipped ideas)")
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
        if m.group("raw"):
            open_tag = re.match(r"<\w+" + _ATTRS + ">", t).group(0)
            stack[-1].children.append(Node("raw", t, m.group("raw").lower(), attrs_of(open_tag)))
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

    def __init__(self, table, page=None):
        self.table = table
        self.keys, self.missing, self.problems = [], [], []
        self.live, self.up = LIVE_DATA.get(page), []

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
        if self.live and self.live(node, self.up):
            tag = node.src
            if " lang=" not in tag and self.table is not None:
                tag = re.sub(r"(/?>)$", r' lang="en"\1', tag)
            return tag + "".join(c.source() for c in node.children) + node.end
        tag = self.start_tag(node)
        self.up.append(node)
        body, english = self.children(node.children)
        self.up.pop()
        if english and node.name != "#root" and " lang=" not in tag:
            tag = re.sub(r"(/?>)$", r' lang="en"\1', tag)
        return tag + body + node.end

    def children(self, nodes):
        """(markup, whether a string directly here stayed English)"""
        out, run, english = [], [], False
        for n in nodes + [None]:
            if n is not None and (n.kind in ("text", "comment") or (is_inline(n) and not (self.live and n.kind == "el" and self.live(n, self.up)))):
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
        counts = []
        encoded = self.encode(core, holes, counts)
        lead += re.match(r"[ \t\r\n]*", core[0].src if core[0].kind == "text" else "").group(0)
        if core[-1].kind == "text":
            tail = core[-1].src[len(core[-1].src.rstrip(" \t\r\n")):] + tail
        versions = VERSION.findall(encoded)
        key = VERSION.sub("{v}", WS.sub(" ", encoded).strip(" "))
        for m in OLDER.finditer(key):  # the queue's "Show 163 older shipped ideas" grows with every release
            counts.append(m.group(2))
        key = OLDER.sub(r"\1{n}\3", key)
        original = "".join(n.source() for n in core).strip(" \t\r\n")
        if not any(c.isalpha() for c in HOLE.sub("", key).replace("{v}", "")):
            return lead + original + tail, False
        tr = self.lookup(key)
        if tr is None:
            return lead + original + tail, self.table is not None
        for v in versions:
            tr = tr.replace("{v}", v, 1)
        for c in counts:
            tr = tr.replace("{n}", c, 1)
        return lead + self.decode(tr, key, holes) + tail, False

    def encode(self, nodes, holes, counts=None):
        out = []
        for n in nodes:
            if n.kind == "text":
                out.append(WS.sub(" ", html.unescape(n.src)))
                continue
            if n.kind == "el" and "data-founding-taken" in n.attrs and counts is not None:
                # the Founding Members count changes with every new member (votes/export.py, onboarding): one {n}
                # placeholder in the key, so a new count never drops the sentence back to English
                i = len(holes) + 1
                holes.append((n, True))
                counts.append("".join(c.src for c in n.children if c.kind == "text").strip())
                out.append(f"<{i}>{{n}}</{i}>")
                continue
            i = len(holes) + 1
            if n.kind != "el" or kept_as_is(n) or n.name in VOID:
                holes.append((n, False))
                out.append(f"<{i}/>")
            else:
                holes.append((n, True))
                out.append(f"<{i}>" + self.encode(n.children, holes, counts) + f"</{i}>")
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


# Said in Latin letters in every language, whether or not the English sentence spells them out ("frames a second").
TECH_WORDS = {"fps", "gpu", "faq", "sso", "gui", "python", "notarization"}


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
    # Chinese, Japanese and Korean count in 万 and 億: "104 million" is rightly written 1億400万
    millions = {str(int(a) * 100 + int(b or 0) // 100) for a, b in re.findall(r"(\d+) ?[億亿억](?: ?(\d+) ?[万萬만])?", digits(plain))
                if int(b or 0) % 100 == 0}
    for n in re.findall(r"\d+", digits(plain_key)):
        if n not in digits(plain) and n not in millions:
            return f"the number {n} is gone"
    if plain_key.count("$") and not plain.count("$"):
        return "the price lost its currency sign"
    for brand in ("SculptForge", "Discord", "GitHub", "Blender", "Unreal", "OpenUSD", "Python"):
        if brand in plain_key and brand not in plain:
            return f"the name {brand} is gone"
    if code in ("ja", "ko", "ru", "zh-Hans", "zh-Hant"):
        # a Latin word the English does not have is a slip (or somebody else's product name)
        have = plain_key.lower()
        extra = [w for w in re.findall(r"[A-Za-z]{3,}", plain) if w.lower() not in have and w != "SculptForge" and w.lower() not in TECH_WORDS]
        if extra:
            return "Latin words the English does not have: " + ", ".join(extra[:4])
    return None


def public_path(page):
    """The page's address after the site root: "" for the home page, "labs/" for a folder's index."""
    return PRETTY.get(page, page[:-len("index.html")] if posixpath.basename(page) == "index.html" else page)


def lang_url(code, page):
    return SITE + ("" if code == "en" else code + "/") + public_path(page)


def lang_path(code, page):
    """The page's file under website/."""
    return page if code == "en" else f"{code}/{page}"


def lang_href(here, there, page):
    return posixpath.relpath(lang_path(there, page), posixpath.dirname(lang_path(here, page)) or ".")


def root_prefix(code, page):
    """From a page, to website/."""
    return "../" * lang_path(code, page).count("/")


def head_block(code, page, script_strings):
    alts = "".join(f'\n  <link rel="alternate" hreflang="{c}" href="{lang_url(c, page)}">' for c, _, _ in LANGS)
    alts += f'\n  <link rel="alternate" hreflang="x-default" href="{lang_url("en", page)}">'
    if code != "en":
        alts += f'\n  <meta property="og:locale" content="{OG_LOCALE[code]}">'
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
  sessionStorage.setItem("sf-ref",d.referrer);location.replace(%spick+"/%s"+location.search+location.hash)}catch(x){}})();
  </script>""" % (" ".join(TRANSLATED), '"%s"+' % ("../" * page.count("/")) if "/" in page else "", page[:-len("index.html")] if posixpath.basename(page) == "index.html" else page)
    sheet = root_prefix(code, page) + "i18n.css?v=3"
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


def fill(text, name, body, page, optional=False):
    pat = re.compile(r"(<!-- i18n-" + name + r":start -->).*?(<!-- i18n-" + name + r":end -->)", re.S)
    if not pat.search(text):
        if optional:
            return text
        sys.exit(f"website/{page}: the <!-- i18n-{name}:start --> ... <!-- i18n-{name}:end --> markers are missing")
    return pat.sub(lambda m: m.group(1) + body + m.group(2), text, count=1)


def with_blocks(text, code, page, script_strings=None):
    text = fill(text, "head", head_block(code, page, script_strings), page)
    text = fill(text, "switch", switch_block(code, page), page)
    return fill(text, "footer", footer_block(code, page), page, optional=True)  # (a page without a footer)


def relocate(url, code, page):
    """A relative URL of an English page, seen from the same page under website/<lang>/: another translated page stays
    in the language, everything else points back at the English site's file."""
    if not url or url.startswith(("#", "?", "/", "data:")) or re.match(r"[a-zA-Z][\w+.-]*:", url):
        return url
    path, mark, rest = re.match(r"([^?#]*)([?#]?)(.*)", url, re.S).groups()
    here = posixpath.dirname(page)
    target = posixpath.normpath(posixpath.join(here, path))
    index = "index.html" if target == "." else target + "/index.html"
    if target in PAGES or index in PAGES or target + ".html" in PAGES:
        return url
    new = posixpath.relpath(target, posixpath.join(code, here) if here else code)
    return new + ("/" if path.endswith("/") else "") + mark + rest


def relocate_page(text, code, page):
    def move(url):
        return relocate(url, code, page)

    def srcset(value):
        return ", ".join(" ".join([move(p.split()[0]), *p.split()[1:]]) for p in value.split(",") if p.strip())

    def tag(m):
        t = m.group(0)
        if "data-sf-lang" in t or 'rel="alternate"' in t or "i18n.css" in t:
            return t
        t = re.sub(r'(\s(?:href|src|poster)=")([^"]*)(")', lambda a: a.group(1) + move(a.group(2)) + a.group(3), t)
        if t.startswith("<a"):  # our own pages written out in full ("sculptforge.app/...") stay in the language too
            t = re.sub(r'(\shref=")' + re.escape(SITE) + r'([^"?#]*)',
                       lambda a: a.group(1) + (lang_url(code, a.group(2) or "index.html")
                                               if (a.group(2) or "index.html") in PAGES else SITE + a.group(2)), t)
        t = re.sub(r'(\s(?:srcset|imagesrcset)=")([^"]*)(")', lambda a: a.group(1) + srcset(a.group(2)) + a.group(3), t)
        return re.sub(r"url\((['\"]?)([^)'\"]+)\1\)", lambda a: f"url({a.group(1)}{move(a.group(2))}{a.group(1)})", t)

    parts = re.split(r"(?s)(?<=<script>)(.*?)(?=</script>)|(?<=<style>)(.*?)(?=</style>)", text)
    out, script, style = [parts[0]], parts[1::3], parts[2::3]
    out[0] = re.sub(r"<[a-zA-Z]" + _ATTRS + ">", tag, parts[0])
    for js, css, rest in zip(script, style, parts[3::3]):
        if js is not None:
            out.append(js)
        else:
            out.append(re.sub(r"url\((['\"]?)([^)'\"]+)\1\)", lambda a: f"url({a.group(1)}{move(a.group(2))}{a.group(1)})", css))
        out.append(re.sub(r"<[a-zA-Z]" + _ATTRS + ">", tag, rest))
    return "".join(out)


def translate_page(source, code, page, table):
    r = Renderer(table, page)
    tree = parse(with_blocks(source, code, page))
    body = r.element(tree)
    words = {}
    scripts = re.findall(r"(?s)<script>(.*?)</script>", source)
    scripts += [(WEB / s).read_text(encoding="utf-8") for s in SHARED_SCRIPTS if re.search(r'<script src="(\.\./)*' + re.escape(s), source)]
    for node_js in scripts:
        for lit in SCRIPT_STRING.findall(node_js):
            english = re.sub(r"\\(.)", r"\1", lit[1:-1])
            new, found = r.text(english)
            if found and table is not None:
                words[english] = new
    if table is None:
        return "", r
    body = fill(body, "head", head_block(code, page, words), page)
    # data-root: from here to the English page's folder, for scripts that fetch data files beside it
    root = posixpath.relpath(posixpath.dirname(page) or ".", posixpath.dirname(lang_path(code, page))) + "/"
    body = body.replace('<html lang="en">', f'<html lang="{code}" data-root="{root}">', 1)
    body = body.replace(f'<link rel="canonical" href="{lang_url("en", page)}">', f'<link rel="canonical" href="{lang_url(code, page)}">', 1)
    body = body.replace(f'<meta property="og:url" content="{lang_url("en", page)}">', f'<meta property="og:url" content="{lang_url(code, page)}">', 1)
    body = relocate_page(body, code, page)
    note = f"<!-- Generated by tools/brand/site_i18n.py from website/{page} and tools/brand/site_i18n/{code}.json: edit those, not this file. -->"
    return body.replace("<!doctype html>", "<!doctype html>\n" + note, 1), r


def tables():
    out = {}
    for code in TRANSLATED:
        f = STRINGS / f"{code}.json"
        out[code] = json.loads(f.read_text(encoding="utf-8")) if f.exists() else {}
    return out


def usable(strings):
    """(the tables without their bad strings, what is wrong with those)"""
    good, bad = {}, []
    for code, table in strings.items():
        good[code] = {}
        for key, tr in table.items():
            why = bad_string(code, key, tr)
            if why:
                bad.append(f"{code}: {why}: {key!r} -> {tr!r}")
            else:
                good[code][key] = tr
    return good, bad


def release_missing(version):
    """{English string: [languages]} the home page would show in English once VERSION's news is written into it
    (release.sh's step bump: the changes/ notes go into docs/guide/whats-new.md, tools/guide/build_site.py writes it)."""
    sys.path[:0] = [str(ROOT / "tools" / "guide"), str(ROOT / "tools" / "release")]
    import assemble_notes
    import build_site
    md = (ROOT / "docs/guide/whats-new.md").read_text(encoding="utf-8")
    md = assemble_notes.whats_new(md, version, assemble_notes.fragments(ROOT))  # their highlights are card words too
    _, versions, groups, _ = build_site.build_whats_new(md, version)
    news = types.SimpleNamespace(versions=versions, groups=groups, detailed=min(build_site.WN_DETAILED, len(versions)))
    source = build_site.home_html((WEB / "index.html").read_text(encoding="utf-8"), news)
    out = collections.defaultdict(list)
    for code, table in usable(tables())[0].items():
        for key in dict.fromkeys(translate_page(source, code, "index.html", table)[1].missing):
            out[key].append(code)
    return out


def build():
    """{path: content} for every page the script owns, plus the report."""
    files, missing, unused = {}, collections.defaultdict(dict), {}
    strings = tables()
    used = collections.defaultdict(set)
    good, bad = usable(strings)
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
    paths = ["website/" + p for p in PAGES if p not in AUTO] + ["website/" + s for s in SHARED_SCRIPTS] + ["tools/brand/site_i18n.py", "tools/brand/site_i18n"]
    r = subprocess.run(["git", "diff", "--quiet", "origin/main", "--", *paths], cwd=ROOT, capture_output=True)
    return r.returncode != 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--extract", action="store_true")
    ap.add_argument("--release", metavar="X.Y.Z")
    args = ap.parse_args()
    if args.release:
        missing = release_missing(args.release)
        for key, codes in missing.items():
            print(f"site_i18n: no translation ({'all languages' if codes == TRANSLATED else ', '.join(codes)}): "
                  + json.dumps(key, ensure_ascii=False))
        return 1 if missing else 0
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
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(files[path], encoding="utf-8")
    print(f"site_i18n: wrote {len(stale)} of {len(files)} files")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
