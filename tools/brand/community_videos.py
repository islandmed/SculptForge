#!/usr/bin/env python3
"""Rewrites the "Community videos" row of website/index.html from website/community-videos.json.
Directly below the hero: a 3D stage (forge.js, video-stage.js, models in website/media/stage) over a deck of cards
(video-deck.js) for browsers without WebGL. The youtube-nocookie player is created on Play only. Run from the repo root: python3 tools/brand/community_videos.py"""
import html, json, re, sys
from pathlib import Path

# Makes room for the 3D stage before the first paint, only in a browser that can show it (video-stage.js fills it).
BOOT = """<script>(function(){var s=document.getElementById("demos");if(!window.DecompressionStream||!window.createImageBitmap||!window.IntersectionObserver||!window.WebGLRenderingContext||/[?&]cards\\b/.test(location.search))return;var d=document.createElement("div");d.className="fs";s.insertBefore(d,s.firstChild);s.classList.add("fs-on");addEventListener("load",function(){if(!d.firstChild){d.remove();s.classList.remove("fs-on")}})})()</script>"""

ROOT = Path(__file__).resolve().parents[2]
PAGE = ROOT / "website/index.html"
DATA = ROOT / "website/community-videos.json"
START, END = "<!-- community-videos:start -->", "<!-- community-videos:end -->"
PLAY = '<svg viewBox="0 0 24 24" width="16" height="16" aria-hidden="true"><path d="M8 5.5v13a1 1 0 0 0 1.5.86l10.5-6.5a1 1 0 0 0 0-1.72L9.5 4.64A1 1 0 0 0 8 5.5z" fill="currentColor"/></svg>'



def note(v):
    e = html.escape
    if not v.get("since"):
        return ""
    items = "".join(f'<li>{e(i["text"])} <a href="{e(i["href"])}">Details</a></li>' for i in v["since"])
    still = v.get("still")
    tail = ""
    if still:
        t = e(still["text"]).replace(e(still["link"]), f'<a href="{e(still["href"])}">{e(still["link"])}</a>')
        tail = f"<p>{t}</p>"
    return f'<details class="cv-note"><summary>{e(v["since_label"])}</summary><ul>{items}</ul>{tail}</details>'


def card(v):
    e = html.escape
    for k in ("id", "title", "caption", "by", "channel", "model"):
        if not v.get(k):
            sys.exit(f"community-videos.json: entry missing {k}: {v}")
    if not re.fullmatch(r"[A-Za-z0-9_-]{11}", v["id"]):
        sys.exit(f"community-videos.json: bad video id {v['id']}")
    if v.get("thumb") and not (ROOT / "website" / v["thumb"]).exists():
        sys.exit(f"community-videos.json: no thumbnail website/{v['thumb']}")
    watch = f"https://www.youtube.com/watch?v={v['id']}"
    pic, look = v.get("picture"), v.get("look", "gold")
    src = pic or f"media/deck-{look}.webp"
    if not v.get("lead") and not (ROOT / "website" / src).exists():
        sys.exit(f"community-videos.json: no picture website/{src}")
    size = 'width="640" height="538"' if pic else 'width="440" height="440"'
    lead, play = v.get("lead"), e(v.get("play", "Play"))
    art = f'<div class="vd-art{" vd-pic" if pic else ""}" aria-hidden="true"><img src="{src}" alt="" {size} loading="lazy" decoding="async" draggable="false"></div>'
    if lead:  # the big first card: our lion, wide on a desk and tall on a phone
        art = '<div class="vd-art" aria-hidden="true"><picture><source media="(max-width: 700px)" srcset="media/stage-lion-900.webp"><img src="media/stage-lion-1800.webp" alt="" width="1800" height="1000" loading="lazy" decoding="async" draggable="false"></picture></div>'
    anchor = f' id="{e(v["anchor"])}"' if v.get("anchor") else ""
    kind = (" data-lead" if lead else "" if pic else f' data-look="{look}"') + f' data-glow="{e(v.get("glow", "#d9982e"))}"'
    return f'''          <li class="vd-item{' vd-lead' if lead else ''}"{anchor}{kind} data-embed="https://www.youtube-nocookie.com/embed/{v['id']}?rel=0&amp;autoplay=1" data-title="{e(v['title'])}">
            <article class="vd-card">
              {art}
              <div class="vd-body">
                <h3 class="vd-title">{e(v['title'])}</h3>
                <p class="vd-name"><a href="{e(v['channel'])}" rel="noopener" translate="no">{e(v['by'])}</a></p>
                <p class="vd-caption">{e(v['caption'])}</p>
                <div class="vd-act"><button type="button" class="vd-play" aria-label="Play: {e(v['title'])}">{PLAY}{play}</button>
                <a class="vd-yt" href="{watch}" rel="noopener">Watch on YouTube</a></div>
                {note(v)}
              </div>
            </article>
          </li>'''


def main():
    vids = json.loads(DATA.read_text())["videos"]
    models = " ".join(v["model"] for v in vids)
    for m in models.split():
        for ext in ("bin", "webp"):
            if not (ROOT / f"website/media/stage/{m}.{ext}").exists():
                sys.exit(f"community-videos.json: no 3D model website/media/stage/{m}.{ext}")
    body = f'''{START}
    <section id="demos" data-models="{models}" class="section cv vd" aria-labelledby="cv-title">
      {BOOT}
      <div class="wrap vd-head" id="community-videos">
        <h2 id="cv-title">From the community</h2>
      </div>
      <div class="vd-deck">
        <ul class="vd-track" tabindex="0" aria-labelledby="cv-title">
{chr(10).join(card(v) for v in vids)}
        </ul>
        <div class="vd-player" hidden><button type="button" class="vd-back"><span aria-hidden="true">&larr;</span> Back to the videos</button><div class="vd-frame"></div></div>
      </div>
      <div class="wrap">
        <div class="vd-nav" hidden><button type="button" class="vd-step" data-step="-1" aria-label="Previous video"><span aria-hidden="true">&larr;</span></button><div class="vd-dots"></div><button type="button" class="vd-step" data-step="1" aria-label="Next video"><span aria-hidden="true">&rarr;</span></button></div>
        <p class="ha-featured">Featured on InspirationTuts, VOIDART SCHOOL and <a href="https://www.youtube.com/@asknk" rel="noopener">askNK</a></p>
        <p class="vd-credit">Walkthroughs and experiments from artists using SculptForge. A video loads from YouTube only when you press play.</p>
        <p class="vd-credit">Lion head: <a href="https://polyhaven.com/a/lion_head" rel="noopener">Poly Haven</a> scan by Tina (CC0). <span class="fs-not">Human head: ICT-FaceKit (MIT). All pictures rendered in SculptForge.</span></p>
      </div>
    </section>
    {END}'''
    s = PAGE.read_text()
    if START in s:
        s = re.sub(re.escape(START) + r".*?" + re.escape(END), lambda m: body, s, flags=re.S)
    else:
        sys.exit("website/index.html: no community-videos block")
    PAGE.write_text(s)
    print(f"community videos: {len(vids)} in website/index.html")


main()
