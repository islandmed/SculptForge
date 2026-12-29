// Community videos deck on the home page: native sideways scrolling (scroll-snap) moves the cards; this file adds the turn of the
// lion (wireframe, clay, lit: tied to the finger), the ring in depth, the light, mouse drag, arrow keys, dots and the player. Without it the row still scrolls and every card has its YouTube link.
(function () {
  "use strict";
  var deck = document.querySelector(".vd-deck"); if (!deck) return;
  var track = deck.querySelector(".vd-track"), items = [].slice.call(track.children), nav = document.querySelector(".vd-nav");
  var player = deck.querySelector(".vd-player"), frame = deck.querySelector(".vd-frame"), dotsBox = nav.querySelector(".vd-dots");
  var steps = nav.querySelectorAll(".vd-step"), calm = matchMedia("(prefers-reduced-motion: reduce)");
  var FRAMES = 15, COLS = 5, MID = 7, SIZE = 440;
  var cards = items.map(function (el) {
    var c = document.createElement("canvas"); c.width = c.height = SIZE;
    return { el: el, card: el.querySelector(".vd-card"), pan: el.querySelector(".vd-pic img"), art: el.querySelector(".vd-art"), canvas: c, ctx: c.getContext("2d"), sheet: null, asked: !el.dataset.look, shown: "", x: 0 };
  });
  var section = deck.parentNode, head = section.querySelector(".vd-head"), wide = matchMedia("(min-width: 1100px)"); section.classList.add("vd-js");
  var active = -1, queued = false, seen = false, drag = null, moved = false, step = 1, lean = 0, playing = null;

  // The light: one soft glow per card behind the deck (only its opacity moves), and a thin rim that runs round the arriving card.
  cards.forEach(function (c) {
    c.glow = document.createElement("div"); c.glow.className = "vd-glow"; c.glow.style.background = "radial-gradient(closest-side, " + c.el.dataset.glow + "94, " + c.el.dataset.glow + "33 52%, transparent)";
    deck.insertBefore(c.glow, track);
    c.shade = document.createElement("div"); c.shade.className = "vd-shade"; c.card.appendChild(c.shade);
    c.rim = document.createElement("div"); c.rim.className = "vd-rim"; c.turn = document.createElement("i"); c.rim.appendChild(c.turn); c.card.appendChild(c.rim);
  });
  var shared = {}, last = 0, tilt = 0; // the wireframe and the clay turn, the same for every lion; and the cards' weight
  function ease(t) { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); }

  function measure() { // reads the layout once; scrolling afterwards reads scrollLeft only
    cards.forEach(function (c) { c.x = c.el.offsetLeft + c.el.offsetWidth / 2; });
    step = cards.length > 1 ? cards[1].x - cards[0].x : 1; paint();
  }
  // The turning lions load one at a time, nearest first, and only while nothing moves: decoding one mid-swipe would cost a frame.
  var busy = false, quiet = 0;
  function next() {
    clearTimeout(quiet); if (busy || !seen || calm.matches) return;
    quiet = setTimeout(function () {
      if (drag) return next();
      var name = !shared.wire ? "wire" : !shared.clay ? "clay" : "";
      if (name) { // both first: a lion needs them to form
        shared[name] = busy = true;
        return fetch("/media/deck-" + name + "-turn.webp").then(function (r) { if (!r.ok) throw r.status; return r.blob(); }).then(createImageBitmap).then(function (b) { shared[name] = b; })
          .catch(function () { }).then(function () { busy = false; next(); });
      }
      var c = cards.filter(function (x) { return !x.asked; }).sort(function (p, q) { return Math.abs(cards.indexOf(p) - active) - Math.abs(cards.indexOf(q) - active); })[0];
      if (!c) return; c.asked = busy = true;
      fetch("/media/deck-" + c.el.dataset.look + "-turn.webp").then(function (r) { if (!r.ok) throw r.status; return r.blob(); }).then(createImageBitmap).then(function (bmp) {
        c.sheet = bmp; c.shown = ""; c.fresh = true; ask();
      }).catch(function () { }).then(function () { busy = false; next(); });
    }, 160);
  }
  function paint() {
    queued = false;
    var mid = track.scrollLeft + track.clientWidth / 2, best = 0;
    cards.forEach(function (c, i) { if (Math.abs(c.x - mid) < Math.abs(cards[best].x - mid)) best = i; });
    if (head) head.style.opacity = wide.matches ? Math.max(0, 1 - (mid - cards[0].x) / step * 8).toFixed(3) : 1;
    // Cards stand on a ring seen from outside: the angle follows the finger 1:1. When it moves fast they lean a little and swing back.
    var v = (mid - last) / step; last = mid; tilt += (Math.max(-9, Math.min(9, v * 70)) - tilt) * 0.2; if (Math.abs(tilt) > 0.06) ask(); else tilt = 0;
    var P = 1200, A = 0.6, R = Math.min(step * 1.86, 760);
    if (!calm.matches) cards.forEach(function (c, i) {
      var d = (c.x - mid) / step, a = Math.abs(d), near = Math.max(0, 1 - a);
      var lit = near > 0; if (lit !== c.on) { c.on = lit; c.glow.style.visibility = lit ? "visible" : "hidden"; } if (lit) c.glow.style.opacity = ease(near).toFixed(3);
      var off = a > 2.5, up = 9 - Math.round(a);
      if (off !== c.off) { c.off = off; c.card.style.visibility = off ? "hidden" : ""; } if (off) return;
      if (up !== c.up) { c.up = up; c.el.style.zIndex = up; }
      var t = d * A, z = R * (Math.cos(t) - 1), x = R * Math.sin(t) * P / (P - z);
      c.card.style.transform = "translateX(" + (x - d * step).toFixed(1) + "px) perspective(" + P + "px) translateZ(" + z.toFixed(1) + "px) rotateY(" + (t * 57.3 + tilt).toFixed(2) + "deg)";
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
  // One lion: wireframe while it is away, clay as it comes, lit in the middle. Two slanted fronts sweep over it, placed by the finger alone.
  function lion(c, d, look) {
    var near = 1 - Math.min(1, Math.abs(d)), f = Math.max(0, Math.min(FRAMES - 1, Math.round(MID + Math.max(-1, Math.min(1, d)) * MID + look)));
    var both = shared.wire && shared.wire.width && shared.clay && shared.clay.width, one = both ? Math.round(ease((near - 0.3) / 0.56) * 120) : 120, two = both ? Math.round(ease((near - 0.52) / 0.46) * 120) : 120;
    var key = f + " " + one + " " + two + (d < 0 ? "l" : "r"); if (key === c.shown) return; c.shown = key;
    var g = c.ctx, slant = SIZE * 0.22, way = d < 0 ? -1 : 1;
    function put(bmp) { var s = bmp.width / COLS; g.drawImage(bmp, (f % COLS) * s, Math.floor(f / COLS) * s, s, s, 0, 0, SIZE, SIZE); }
    function edge(n) { var e = -slant + (SIZE + 2 * slant) * n / 120; return way > 0 ? e : SIZE - e; } // from the side the card leaves behind
    function band(from, to, bmp) { // the part between two fronts
      if (from === to) return; var p = edge(from), q = edge(to);
      g.save(); g.beginPath(); g.moveTo(p + slant, 0); g.lineTo(q + slant, 0); g.lineTo(q - slant, SIZE); g.lineTo(p - slant, SIZE); g.closePath(); g.clip(); put(bmp); g.restore();
    }
    g.clearRect(0, 0, SIZE, SIZE);
    if (one >= 120 && two >= 120) put(c.sheet);
    else {
      if (one <= 0) put(shared.wire); else { band(0, two, c.sheet); band(two, one, shared.clay); band(one, 120, shared.wire); }
      g.globalCompositeOperation = "source-atop"; // the fronts glow on the lion only
      [one, two].forEach(function (n) {
        if (n <= 0 || n >= 120) return; var e = edge(n); g.lineWidth = 14; g.strokeStyle = "rgba(255,190,120,0.28)"; g.beginPath(); g.moveTo(e + slant, 0); g.lineTo(e - slant, SIZE); g.stroke(); g.lineWidth = 2.5; g.strokeStyle = "rgba(255,240,222,0.95)"; g.stroke();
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
    var v = e.timeStamp - d.t > 80 ? 0 : d.v, to = (track.scrollLeft - v * 220 + track.clientWidth / 2 - cards[0].x) / step;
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
  new IntersectionObserver(function (es, o) { if (es.some(function (x) { return x.isIntersecting; })) { seen = true; o.disconnect(); next(); } }, { rootMargin: "400px" }).observe(deck);
  new ResizeObserver(function () { var i = active < 0 ? 0 : active; measure(); go(i, "instant"); }).observe(track);
  addEventListener("hashchange", hash); measure(); hash();
  function hash() { var i = items.findIndex(function (el) { return el.id && "#" + el.id === location.hash; }); if (i >= 0) go(i, "instant"); }
  document.querySelectorAll('a[href="#video-asknk"]').forEach(function (a) {
    a.addEventListener("click", function (e) { var i = items.findIndex(function (el) { return el.id === "video-asknk"; }); if (i < 0) return; e.preventDefault(); stop(); deck.scrollIntoView({ block: "center", behavior: calm.matches ? "auto" : "smooth" }); go(i); });
  });
})();
