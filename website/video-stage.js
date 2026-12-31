// The videos as one stage: a sculpt that comes apart into points and is forged into the next one, tied to the finger (forge.js draws it).
// Built from the cards already in the page. No WebGL, an old browser or any failure: the cards stay as they are.
(function () {
  "use strict";
  var home = document.currentScript.src; // the models lie beside this file, whatever the page's language folder
  var sec = document.getElementById("demos"), q = new URLSearchParams(location.search); var st = sec && sec.querySelector(".fs"); if (!st) return; if (!window.Forge) return st.remove(), sec.classList.remove("fs-on"); // (the page made the empty stage if this browser can show it)
  var LOOK = { lion: 1.3, bauble: 1.25, ring: 1.35, horn: 1.35, engine: 1.35, ball: 1.3 }, SWAY = { ring: 0.42, ball: 0.4, engine: 0.26, horn: 0.2 }, items = [].slice.call(sec.querySelectorAll(".vd-item")), names = sec.dataset.models.split(" ");
  var calm = matchMedia("(prefers-reduced-motion: reduce)"), phone = matchMedia("(max-width: 700px)"), last = items.length - 1;
  function el(tag, cls, html) { var e = document.createElement(tag); e.className = cls; if (html) e.innerHTML = html; return e; }
  function svg(d, s) { return '<svg viewBox="0 0 24 24" width="' + s + '" height="' + s + '" aria-hidden="true">' + d + "</svg>"; }
  var CHEV = svg('<path d="M9.5 5.5 16 12l-6.5 6.5" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>', 28);
  var cv = el("canvas", ""), nav = el("div", "vd-nav"), dotsBox = el("div", "vd-dots"), player = el("div", "vd-player"), frame = el("div", "vd-frame"), back = sec.querySelector(".vd-back").cloneNode(true);
  st.tabIndex = 0; st.setAttribute("role", "group"); st.setAttribute("aria-labelledby", "cv-title"); cv.setAttribute("aria-hidden", "true"); back.type = "button"; player.hidden = true; player.append(back, frame);
  var glows = [], words = [], dots = [], btn = [-1, 1].map(function (d) { var b = el("button", "vd-step", CHEV); b.type = "button"; b.dataset.step = d; b.setAttribute("aria-label", sec.querySelector('.vd-step[data-step="' + d + '"]').getAttribute("aria-label")); return b; });
  items.forEach(function (it, i) {
    var g = el("div", "fs-g"), c = it.dataset.glow, w = it.querySelector(".vd-body").cloneNode(true), d = el("button", "vd-dot"), play = w.querySelector(".vd-play"), old = play.querySelector("svg"), tri = el("span", "vd-tri"), t = w.querySelector(".vd-title");
    g.style.background = "radial-gradient(closest-side, " + c + "59, " + c + "1c 52%, transparent)"; w.className = "fs-t"; t.textContent = t.textContent.replace("-", "\u2011");
    tri.setAttribute("aria-hidden", "true"); play.replaceChild(tri, old); tri.appendChild(old); play.addEventListener("click", function () { arrive(); open(shown, words[shown].querySelector(".vd-play")); });
    d.type = "button"; d.setAttribute("aria-label", it.dataset.title); d.addEventListener("click", function () { go(i); });
    glows.push(g); words.push(w); dots.push(d); dotsBox.appendChild(d);
  });
  nav.append(btn[0], dotsBox, btn[1]); st.append.apply(st, glows.concat([cv, el("h2", "", sec.querySelector("h2").innerHTML)], words, [nav, player]));

  var pos = 0, vel = 0, to = 0, hop = null, after = null, sway = 0.13, drag = null, forge = null, models = [], asked = [], clock = 0, yaw = 0, near = false, seen = false, run = 0, t0 = 0, touched = 0, fade = 1, shown = 0, opened = null;
  function clamp(v, a, b) { return Math.max(a, Math.min(b, v)); }
  function span(v, a, b) { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
  function at(k) { return hop && hop.slot === k ? hop.goal : k; } // a jump over several videos is one change, straight to the goal
  function layout() {
    if (!forge) return; var w = cv.clientWidth, h = cv.clientHeight; if (!w) return;
    if (phone.matches) { forge.left = -2; forge.top = 1 - 116 / h; var free = words[0].offsetTop + words[0].offsetHeight - tallest() - 70, m = Math.min(w, h); forge.x = 0; forge.y = 1 - 2 * (62 + free / 2) / h; forge.scale = clamp(free / m / 0.96, 0.3, 0.94); }
    else { forge.left = 2 * (words[0].offsetLeft + words[0].offsetWidth) / w - 1.06; forge.top = 1; forge.x = clamp(0.34, 0, 1); forge.y = 0.03; forge.scale = 0.9; }
    wake();
  }
  function tallest() { return Math.max.apply(null, words.map(function (e) { return e.lastElementChild.offsetTop + e.lastElementChild.offsetHeight - e.firstElementChild.offsetTop; })); }
  function paint() {
    var i = clamp(Math.floor(pos), 0, last - 1), T = clamp(pos - i, 0, 1), a = models[at(i)], b = models[at(i + 1)], alpha = fade;
    if (hop && hop.slot < 0) { i = -1; T = clamp(pos + 1, 0, 1); a = models[hop.goal]; b = models[0]; }
    if (hop && hop.slot > last) { i = last; T = clamp(pos - last, 0, 1); a = models[last]; b = models[hop.goal]; }
    if (forge) {
      if (!a || !b) { var one = T < 0.5 ? a : b; alpha *= one ? Math.abs(1 - 2 * T) : 0; a = b = one; T = 0; } // not loaded yet: it only fades
      if (a) forge.draw(a, b, T, yaw + (calm.matches ? 0 : Math.sin(clock * 0.7) * sway), 0.03 + (calm.matches ? 0 : Math.sin(clock * 0.4) * 0.03), clock);
      cv.style.opacity = alpha.toFixed(3);
    }
    var on = at(Math.round(pos));
    words.forEach(function (e, k) { // the words follow the same front: the old ones are wiped away, the new ones come in right behind it
      var s = hop ? (k === hop.goal ? hop.slot : k === hop.slot ? 99 : k) : k, d = pos - s, out = 0, inn = 1;
      if (calm.matches) { out = k === on ? 0 : 1; e.style.opacity = fade; } else { out = d > 0 ? span(d, 0.06, 0.42) : 0; inn = d < 0 ? span(1 + d, 0.2, 0.6) : 1; if (hop && hop.slot < hop.from) { inn = d > 0 ? span(1 - d, 0.2, 0.6) : 1; out = d < 0 ? span(-d, 0.06, 0.42) : 0; } }
      var show = out < 1 && inn > 0; e.style.visibility = show ? "" : "hidden"; if (!show) return;
      var m = "none"; if (out) { var x = out * 130 - 30; m = "linear-gradient(100deg, transparent " + x + "%, #000 " + (x + 30) + "%)"; } else if (inn < 1) { var y = inn * 130; m = "linear-gradient(100deg, #000 " + (y - 30) + "%, transparent " + y + "%)"; }
      e.style.webkitMaskImage = e.style.maskImage = m;
    });
    glows.forEach(function (g, k) { var s = hop ? (k === hop.goal ? hop.slot : k === hop.slot ? 99 : k) : k; g.style.opacity = Math.max(0, 1 - Math.abs(pos - s)).toFixed(3); });
    if (on !== shown || !dots[on].hasAttribute("aria-current")) { shown = on; dots.forEach(function (d, k) { if (k === on) d.setAttribute("aria-current", "true"); else d.removeAttribute("aria-current"); }); want(); }
    var end = goal(); btn[0].disabled = end <= 0; btn[1].disabled = end >= last;
  }
  function settle() { if (hop && Math.abs(pos - hop.slot) < 0.12) { pos += hop.goal - hop.slot; to = hop.goal; hop = null; } }
  function step(dt) { // a spring with a little overshoot, the same at any frame rate
    clock += dt;
    if (!drag && !calm.matches) {
      var n = Math.max(1, Math.ceil(dt / 0.004)), h = dt / n; for (var k = 0; k < n; k++) { vel += ((to - pos) * 62 - vel * 12.6) * h; pos += vel * h; }
      if (Math.abs(to - pos) < 0.0006 && Math.abs(vel) < 0.004) { pos = to; vel = 0; if (hop) { pos = to = hop.goal; hop = null; } }
    }
    sway += ((SWAY[names[at(Math.round(pos))]] || 0.13) - sway) * Math.min(1, dt * 2);
    if (!hop && after !== null) { var g = after; after = null; go(g); }
    yaw += (clamp(-(drag ? drag.v : vel) * 0.1, -0.5, 0.5) - yaw) * Math.min(1, dt * 7);
    paint();
  }
  function go(i) {
    i = clamp(i, 0, last); wake(); if (calm.matches) { if (i !== to) swap(i); return; } settle(); if (hop) { after = i; return; } var c = Math.round(pos);
    if (Math.abs(i - c) > 1 && Math.abs(pos - c) < 0.02) { hop = { goal: i, slot: c + (i > c ? 1 : -1), from: c }; to = hop.slot; } else to = i;
  }
  function arrive() { var g = goal(); pos = to = g; vel = 0; hop = after = null; fade = 1; paint(); } // Play during a change means the video that is coming
  function goal() { return after !== null ? after : hop ? hop.goal : Math.round(to); }
  function swap(i) { // reduced motion: a plain fade
    to = i; fade = 0; cv.style.transition = "opacity .2s"; words.forEach(function (w) { w.style.transition = "opacity .2s"; w.style.opacity = 0; }); cv.style.opacity = 0;
    setTimeout(function () { pos = to; fade = 1; paint(); }, 210);
  }
  st.addEventListener("pointerdown", function (e) { if (e.button || !e.isPrimary || (settle(), hop) || e.target.closest("a, button, .vd-player")) return; drag = { x: e.clientX, y: e.clientY, p: pos, lx: e.clientX, t: e.timeStamp, v: 0, id: e.pointerId }; if (e.pointerType === "mouse") e.preventDefault(), st.focus({ preventScroll: true }); wake(); });
  addEventListener("pointermove", function (e) {
    if (!drag || e.pointerId !== drag.id) return; var w = Math.min(st.clientWidth * 0.62, 620), p = drag.p - (e.clientX - drag.x) / w; if (p < 0) p *= 0.12; if (p > last) p = last + (p - last) * 0.12; p = clamp(p, drag.p - 1, drag.p + 1);
    var dt = Math.max(1, e.timeStamp - drag.t); drag.v = 0.6 * (-(e.clientX - drag.lx) / w / dt * 1000) + 0.4 * drag.v; drag.lx = e.clientX; drag.t = e.timeStamp; if (!calm.matches) pos = p; else drag.q = p;
  });
  function drop(e) {
    if (!drag || e.pointerId !== drag.id) return; var d = drag, v = e.timeStamp - d.t > 90 ? 0 : d.v, from = Math.round(d.p), now = calm.matches ? d.q === undefined ? pos : d.q : pos; drag = null; vel = calm.matches ? 0 : clamp(v, -4, 4);
    go(clamp(Math.abs(v) > 0.6 ? (v > 0 ? Math.floor(now) + 1 : Math.ceil(now) - 1) : Math.round(now), from - 1, from + 1));
  }
  addEventListener("pointerup", drop); addEventListener("pointercancel", drop);
  btn.forEach(function (b) { b.addEventListener("click", function () { go(goal() + Number(b.dataset.step)); b.classList.remove("is-go"); void b.offsetWidth; b.classList.add("is-go"); }); });
  st.addEventListener("keydown", function (e) { if (opened) { if (e.key === "Escape") close(); return; } var k = { ArrowLeft: goal() - 1, ArrowRight: goal() + 1, Home: 0, End: last }[e.key]; if (k !== undefined && !e.altKey && !e.ctrlKey && !e.metaKey) { e.preventDefault(); go(Math.round(k)); } });

  function open(i, from) { var f = document.createElement("iframe"); f.src = items[i].dataset.embed; f.title = items[i].dataset.title; f.allow = "autoplay; encrypted-media; picture-in-picture; fullscreen"; f.allowFullscreen = true; f.referrerPolicy = "strict-origin-when-cross-origin"; frame.replaceChildren(f); player.hidden = false; opened = from; f.focus(); }
  function close() { frame.replaceChildren(); player.hidden = true; var o = opened; opened = null; wake(); if (o) o.focus(); }
  back.addEventListener("click", close);

  // Models: the one in front first, then its neighbours, then the rest, one after the other and never during a movement.
  var busy = false, looked = false;
  function want() {
    if (busy || !near || !forge) return; if (drag || Math.abs(vel) > 0.01) return void setTimeout(want, 200);
    var c = Math.round(to), i = [c, c + 1, c - 1, c + 2, c - 2, c + 3, c - 3, c + 4, c - 4, c + 5, c - 5].filter(function (k) { return k >= 0 && k <= last && !asked[k]; })[0]; if (i === undefined || !looked && i !== c) return; // the others when somebody looks
    busy = asked[i] = true; var u = new URL("media/stage/" + names[i], home).href;
    Promise.all([Forge.model(u + ".bin", forge.n), fetch(u + ".webp").then(function (r) { if (!r.ok) throw r.status; return r.blob(); }).then(createImageBitmap)]).then(function (r) {
      return new Promise(function (done) { (function quiet() { if (drag || Math.abs(vel) > 0.01) return void setTimeout(quiet, 120); models[i] = forge.model(r[0], r[1], LOOK[names[i]], names[i] === "horn" ? 0.42 : 0); if (i === c && !calm.matches) { cv.style.transition = "opacity .5s"; setTimeout(function () { cv.style.transition = ""; }, 600); } wake(); done(); })(); });
    }).catch(function () { if (i === 0) off(); }).then(function () { busy = false; setTimeout(want, 60); });
  }
  // Slower devices get less: first fewer trails and pixels, measured while it moves.
  var LV = [[3, 1], [2, 0.85], [1, 0.72], [0, 0.6]], lv = 0, base = Math.min(devicePixelRatio || 1, phone.matches ? 1.75 : 1.5), slow = [], times = [], box = null;
  function level(n) { lv = n; forge.trail = LV[n][0]; forge.dpr = Math.max(0.75, base * LV[n][1]); }
  function measure(ms) {
    if (!drag && Math.abs(vel) < 0.02) { slow.length = 0; return; } times.push(ms); if (times.length > 240) times.shift(); slow.push(ms);
    if (slow.length >= 14) { var s = slow.slice().sort(function (a, b) { return a - b; }); if (s[7] > 19.5 && lv < 3) level(lv + 1); slow.length = 0; }
  }
  if (q.has("fps")) { box = el("div", "fs-fps"); box.textContent = "swipe a few times"; st.appendChild(box); }
  function tell() { if (!box || times.length < 5) return; var s = times.reduce(function (a, b) { return a + b; }, 0) / times.length; box.textContent = "while swiping: " + Math.round(1000 / s) + " frames per second, slowest " + Math.round(Math.max.apply(null, times)) + " ms, detail " + (4 - lv) + " of 4, " + cv.width + " x " + cv.height; }

  st.addEventListener("pointerdown", function () { looked = true; }); st.addEventListener("focusin", function () { looked = true; want(); });
  function wake() { touched = performance.now(); if (!run && seen && forge) { t0 = 0; run = requestAnimationFrame(loop); } }
  function loop(t) {
    var moving = drag || vel || pos !== to; if (!seen || opened || (calm.matches || t - touched > 20000) && !moving && models[shown] && t - touched > 400) { step(0); run = 0; return; } // it rests when nobody looks or touches
    run = requestAnimationFrame(loop); if (!moving && t0 && t - t0 < 30) return; // the slow sway needs only half the frames
    var ms = t0 ? t - t0 : 0; t0 = t; if (moving) touched = t; if (ms && ms < 400) { measure(ms); tell(); } step(Math.min(0.1, ms / 1000));
  }
  function start() {
    try { forge = Forge.make(cv, { points: phone.matches ? 24000 : 46000, dpr: base }); } catch (e) { forge = null; }
    if (!forge) return off(); cv.addEventListener("webglcontextlost", off); layout(); addEventListener("resize", layout); if (document.fonts) document.fonts.ready.then(layout); want(); wake();
  }
  function off() { if (!st.isConnected) return; forge = null; seen = false; st.remove(); sec.classList.remove("fs-on"); dispatchEvent(new Event("resize")); }
  paint();
  new IntersectionObserver(function (e, o) { if (e[e.length - 1].isIntersecting) { o.disconnect(); loaded(function () { near = true; start(); }); } }, { rootMargin: "300px 0px" }).observe(st);
  function loaded(then) { // the top of the page comes first
    var idle = window.requestIdleCallback || function (f) { setTimeout(f, 200); }, go2 = function () { idle(then, { timeout: 1500 }); }; if (document.readyState === "complete") go2(); else addEventListener("load", go2);
  }
  new IntersectionObserver(function (e, o) { if (e[e.length - 1].isIntersecting) { o.disconnect(); looked = true; want(); } }, { threshold: 0.4 }).observe(st);
  new IntersectionObserver(function (e) { seen = e[e.length - 1].isIntersecting; if (seen) wake(); }).observe(st);
  if (/^#(demos|community-videos)$/.test(location.hash)) sec.scrollIntoView();
})();
