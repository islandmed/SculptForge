// Community videos deck on the home page: native sideways scrolling (scroll-snap) moves the cards; this file adds the turn of the
// lion (wireframe, clay, lit: tied to the finger), the ring in depth, the light, mouse drag, arrow keys, dots and the player. Without it the row still scrolls and every card has its YouTube link.
(function () {
  "use strict";
  var deck = document.querySelector(".vd-deck"); if (!deck) return;
  var track = deck.querySelector(".vd-track"), items = [].slice.call(track.children), nav = document.querySelector(".vd-nav");
  var player = deck.querySelector(".vd-player"), frame = deck.querySelector(".vd-frame"), dotsBox = nav.querySelector(".vd-dots");
  var steps = nav.querySelectorAll(".vd-step"), calm = matchMedia("(prefers-reduced-motion: reduce)");
  var COLS = 5, phone = matchMedia("(max-width: 700px)");
  var cards = items.map(function (el) {
    var c = document.createElement("canvas"), lead = "lead" in el.dataset, look = el.dataset.look, tall = lead && phone.matches;
    c.width = lead ? (tall ? 900 : 1800) : 440; c.height = lead ? (tall ? 1125 : 1000) : 440;
    var end = lead ? "-" + c.width + ".webp" : "-" + look + ".webp", start = "/media/" + (lead ? "stage-" : "deck-"); // the lead is one crisp picture per state, the others turn: 15 frames in a sheet
    return { el: el, card: el.querySelector(".vd-card"), pan: el.querySelector(".vd-pic img"), art: el.querySelector(".vd-art"), canvas: c, ctx: c.getContext("2d"), frames: lead ? 1 : 15,
      files: lead || look ? ["wire", "clay", "lion"].map(function (k) { return start + (lead ? k : k === "lion" ? "lit" : k) + end; }) : null, wire: null, clay: null, sheet: null, asked: !lead && !look, shown: "", x: 0 };
  });
  var section = deck.parentNode; section.classList.add("vd-js");
  var active = -1, queued = false, seen = false, drag = null, moved = false, step = 1, lean = 0, playing = null;

  // The light: one soft glow per card behind the deck (only its opacity moves), and a thin rim that runs round the arriving card.
  cards.forEach(function (c) {
    c.glow = document.createElement("div"); c.glow.className = "vd-glow"; c.glow.style.background = "radial-gradient(closest-side, " + c.el.dataset.glow + "94, " + c.el.dataset.glow + "33 52%, transparent)";
    deck.insertBefore(c.glow, track);
    c.shade = document.createElement("div"); c.shade.className = "vd-shade"; c.card.appendChild(c.shade);
    c.rim = document.createElement("div"); c.rim.className = "vd-rim"; c.turn = document.createElement("i"); c.rim.appendChild(c.turn); c.card.appendChild(c.rim);
  });
  var last = 0, tilt = 0; // the cards' weight
  function ease(t) { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); }

  function measure() { // reads the layout once; scrolling afterwards reads scrollLeft only
    cards.forEach(function (c) { c.x = c.el.offsetLeft + c.el.offsetWidth / 2; });
    step = cards.length > 2 ? cards[2].x - cards[1].x : 1; last = place(track.scrollLeft + track.clientWidth / 2); paint();
  }
  function place(m) { // where the middle is, counted in cards (the first card is wider than the rest)
    var i = 0; while (i < cards.length - 2 && m > cards[i + 1].x) i++;
    return i + (m - cards[i].x) / (cards[i + 1].x - cards[i].x);
  }
  // Pictures load one card at a time, the one in front, its neighbours and the one after, and while nothing moves: decoding mid-swipe would cost a frame.
  var busy = false, quiet = 0;
  function next() {
    clearTimeout(quiet); if (busy || !seen || calm.matches) return;
    quiet = setTimeout(function () {
      if (drag) return next();
      var c = [active, active + 1, active - 1, active + 2].map(function (i) { return cards[i]; }).filter(function (x) { return x && !x.asked; })[0];
      if (!c) return; c.asked = busy = true;
      Promise.all(c.files.map(function (u) { return fetch(u).then(function (r) { if (!r.ok) throw r.status; return r.blob(); }).then(createImageBitmap); })).then(function (b) {
        c.wire = b[0]; c.clay = b[1]; c.sheet = b[2]; c.shown = ""; c.fresh = true; ask();
      }).catch(function () { }).then(function () { busy = false; next(); });
    }, 160);
  }
  function paint() {
    queued = false;
    var mid = track.scrollLeft + track.clientWidth / 2, best = 0;
    cards.forEach(function (c, i) { if (Math.abs(c.x - mid) < Math.abs(cards[best].x - mid)) best = i; });
    // Cards stand on a ring seen from outside: the angle follows the finger 1:1. When it moves fast they lean a little and swing back.
    var at = place(mid), v = at - last; last = at; tilt += (Math.max(-9, Math.min(9, v * 70)) - tilt) * 0.2; if (Math.abs(tilt) > 0.06) ask(); else tilt = 0;
    var P = 1200, A = 0.6, R = Math.min(step * 1.86, 760);
    if (!calm.matches) cards.forEach(function (c, i) {
      var far = c.x - mid, d = i - at, a = Math.abs(d), near = Math.max(0, 1 - a);
      var lit = near > 0; if (lit !== c.on) { c.on = lit; c.glow.style.visibility = lit ? "visible" : "hidden"; } if (lit) c.glow.style.opacity = ease(near).toFixed(3);
      var off = a > 2.5, up = 9 - Math.round(a);
      if (off !== c.off) { c.off = off; c.card.style.visibility = off ? "hidden" : ""; } if (off) return;
      if (up !== c.up) { c.up = up; c.el.style.zIndex = up; }
      var t = d * A, z = R * (Math.cos(t) - 1), x = Math.abs(d) < 0.001 ? far : far * R * Math.sin(t) * P / (P - z) / (d * step);
      if (i && phone.matches) x -= Math.max(0, 1 - Math.abs(at)) * step * 0.12; // beside the big card the next one still shows its edge
      c.card.style.transform = "translateX(" + (x - far).toFixed(1) + "px) perspective(" + P + "px) translateZ(" + z.toFixed(1) + "px) rotateY(" + (t * 57.3 + tilt).toFixed(2) + "deg)";
      c.shade.style.opacity = Math.min(0.78, a * 0.4).toFixed(3);
      var rim = Math.min(1, a * 7) * Math.min(1, near * 2.2); c.rim.style.opacity = rim.toFixed(3); if (rim > 0) c.turn.style.transform = "rotate(" + (-d * 330).toFixed(1) + "deg)";
      if (c.pan) c.pan.style.transform = "translateX(" + (Math.max(-1.6, Math.min(1.6, d)) * 1.1 + (i === best ? lean * 0.2 : 0)).toFixed(2) + "%)"; // the creator's picture drifts inside its card, untouched
      if (c.sheet) lion(c, d, i === best ? lean : 0);
    });
    if (best !== active) {
      active = best;
      cards.forEach(function (c, i) { c.el.classList.toggle("is-on", i === active); dots[i].setAttribute("aria-current", i === active ? "true" : "false"); });
      steps[0].disabled = active === 0; steps[1].disabled = active === cards.length - 1;
    }
  }
  // One model: wireframe while it is away, clay as it comes, lit in the middle. Two slanted fronts sweep over it, placed by the finger alone.
  function lion(c, d, look) {
    var near = 1 - Math.min(1, Math.abs(d)), f = c.frames < 2 ? 0 : Math.max(0, Math.min(14, Math.round(7 + Math.max(-1, Math.min(1, d)) * 7 + look)));
    var one = Math.round(ease((near - 0.3) / 0.56) * 120), two = Math.round(ease((near - 0.52) / 0.46) * 120);
    var key = f + " " + one + " " + two + (d < 0 ? "l" : "r"); if (key === c.shown) return; c.shown = key;
    var g = c.ctx, W = c.canvas.width, H = c.canvas.height, slant = H * 0.22, thin = W / 440, way = d < 0 ? -1 : 1;
    function put(bmp) { if (c.frames < 2) return g.drawImage(bmp, 0, 0, W, H); var s = bmp.width / COLS; g.drawImage(bmp, (f % COLS) * s, Math.floor(f / COLS) * s, s, s, 0, 0, W, H); }
    function edge(n) { var e = -slant + (W + 2 * slant) * n / 120; return way > 0 ? e : W - e; } // from the side the card leaves behind
    function band(from, to, bmp) { // the part between two fronts
      if (from === to) return; var p = edge(from), q = edge(to);
      g.save(); g.beginPath(); g.moveTo(p + slant, 0); g.lineTo(q + slant, 0); g.lineTo(q - slant, H); g.lineTo(p - slant, H); g.closePath(); g.clip(); put(bmp); g.restore();
    }
    g.clearRect(0, 0, W, H);
    if (one >= 120 && two >= 120) put(c.sheet);
    else {
      if (one <= 0) put(c.wire); else { band(0, two, c.sheet); band(two, one, c.clay); band(one, 120, c.wire); }
      g.globalCompositeOperation = "source-atop"; // the fronts glow on the model only
      [one, two].forEach(function (n) {
        if (n <= 0 || n >= 120) return; var e = edge(n); g.lineWidth = 14 * thin; g.strokeStyle = "rgba(255,190,120,0.28)"; g.beginPath(); g.moveTo(e + slant, 0); g.lineTo(e - slant, H); g.stroke(); g.lineWidth = 2.5 * thin; g.strokeStyle = "rgba(255,240,222,0.95)"; g.stroke();
      });
      g.globalCompositeOperation = "source-over";
    }
    if (c.fresh) { c.fresh = false; c.art.appendChild(c.canvas); }
  }
  function ask() { if (!queued) { queued = true; requestAnimationFrame(paint); } }
  function go(i, how) {
    i = Math.max(0, Math.min(cards.length - 1, i));
    track.scrollTo({ left: cards[i].x - track.clientWidth / 2, behavior: how || (calm.matches ? "auto" : "smooth") });
  }

  var dots = cards.map(function (c, i) {
    var b = document.createElement("button"); b.type = "button"; b.className = "vd-dot";
    b.setAttribute("aria-label", c.el.querySelector(".vd-play").getAttribute("aria-label").replace(/^[^:：]*[:：]\s*/, ""));
    b.addEventListener("click", function () { stop(); go(i); }); dotsBox.appendChild(b); return b;
  });
  nav.hidden = false;
  steps.forEach(function (b) { b.addEventListener("click", function () { stop(); go(active + Number(b.dataset.step)); }); });

  // The player lies over the deck, as wide as the page allows, with a labeled way back; the cards keep their place underneath.
  function play(i) {
    var c = cards[i], f = document.createElement("iframe");
    f.src = c.el.dataset.embed; f.title = c.el.dataset.title;
    f.allow = "accelerometer; autoplay; encrypted-media; picture-in-picture; fullscreen"; f.allowFullscreen = true; f.referrerPolicy = "strict-origin-when-cross-origin";
    frame.replaceChildren(f); player.hidden = false; track.inert = true; playing = c; f.focus();
  }
  function stop(focus) {
    if (!playing) return;
    frame.replaceChildren(); player.hidden = true; track.inert = false; var c = playing; playing = null;
    if (focus) c.el.querySelector(".vd-play").focus({ preventScroll: true });
  }
  player.querySelector(".vd-back").addEventListener("click", function () { stop(true); });
  deck.addEventListener("keydown", function (e) { if (e.key === "Escape" && playing) stop(true); });

  cards.forEach(function (c, i) {
    c.el.querySelector(".vd-play").addEventListener("click", function (e) { e.stopPropagation(); if (moved) return; if (i !== active) go(i); play(i); });
    c.card.addEventListener("click", function (e) { if (moved || e.target.closest("a, button, summary")) return; if (i !== active) go(i); else play(i); });
    c.el.addEventListener("focusin", function (e) { if (i !== active && e.target.matches(":focus-visible")) go(i); });
  });
  track.addEventListener("keydown", function (e) {
    var to = { ArrowLeft: active - 1, ArrowRight: active + 1, Home: 0, End: cards.length - 1 }[e.key];
    if (to === undefined || e.altKey || e.ctrlKey || e.metaKey) return;
    e.preventDefault(); go(to);
  });

  // Mouse: click and drag. Touch and pen keep the browser's own scrolling, so the page never catches.
  track.addEventListener("pointerdown", function (e) {
    moved = false; if (e.pointerType !== "mouse" || e.button !== 0) return;
    drag = { x: e.clientX, left: track.scrollLeft, last: e.clientX, t: e.timeStamp, v: 0 };
  });
  window.addEventListener("pointermove", function (e) {
    if (!drag) return;
    var dx = e.clientX - drag.x;
    if (!moved && Math.abs(dx) > 6) { moved = true; track.classList.add("is-drag"); }
    if (!moved) return;
    var dt = Math.max(1, e.timeStamp - drag.t); drag.v = 0.7 * (e.clientX - drag.last) / dt + 0.3 * drag.v; drag.last = e.clientX; drag.t = e.timeStamp;
    track.scrollLeft = drag.left - dx;
  });
  function drop(e) {
    if (!drag) return;
    var d = drag; drag = null; if (!moved) return;
    var v = e.timeStamp - d.t > 80 ? 0 : d.v, to = place(track.scrollLeft - v * 220 + track.clientWidth / 2);
    go(Math.max(active - 2, Math.min(active + 2, Math.round(to))));
    setTimeout(function () { moved = false; }, 0);
    settle();
  }
  window.addEventListener("pointerup", drop); window.addEventListener("pointercancel", drop);
  track.addEventListener("dragstart", function (e) { e.preventDefault(); });
  function settle() { // snapping comes back once the glide has ended, or it would cut the glide short
    var last = -1, n = 0;
    (function look() {
      if (drag) return;
      if (track.scrollLeft === last) n++; else n = 0;
      last = track.scrollLeft;
      if (n > 4) track.classList.remove("is-drag"); else requestAnimationFrame(look);
    })();
  }
  if (matchMedia("(hover: hover)").matches) track.addEventListener("mousemove", function (e) { // the lion in front looks after the pointer
    if (drag) return; lean = ((e.clientX - deck.getBoundingClientRect().left) / deck.clientWidth - 0.5) * -8; ask();
  });

  track.addEventListener("scroll", function () { ask(); next(); }, { passive: true });
  new IntersectionObserver(function (es, o) { if (es.some(function (x) { return x.isIntersecting; })) { seen = true; o.disconnect(); next(); } }, { rootMargin: "0px 0px -30% 0px" }).observe(deck);
  new ResizeObserver(function () { var i = active < 0 ? 0 : active; measure(); go(i, "instant"); }).observe(track);
  addEventListener("hashchange", hash); measure(); hash();
  function hash() { var i = items.findIndex(function (el) { return el.id && "#" + el.id === location.hash; }); if (i >= 0) go(i, "instant"); }
})();
