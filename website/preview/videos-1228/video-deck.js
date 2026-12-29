// Community videos deck on the home page: native sideways scrolling (scroll-snap) moves the cards; this file adds the turn of the
// lion, the depth, mouse drag, arrow keys, dots and the player. Without it the row still scrolls and every card has its YouTube link.
(function () {
  "use strict";
  var deck = document.querySelector(".vd-deck"); if (!deck) return;
  var track = deck.querySelector(".vd-track"), items = [].slice.call(track.children), nav = document.querySelector(".vd-nav");
  var player = deck.querySelector(".vd-player"), frame = deck.querySelector(".vd-frame"), dotsBox = nav.querySelector(".vd-dots");
  var steps = nav.querySelectorAll(".vd-step"), calm = matchMedia("(prefers-reduced-motion: reduce)");
  var FRAMES = 15, COLS = 5, MID = 7, SIZE = 440;
  var cards = items.map(function (el) {
    var c = document.createElement("canvas"); c.width = c.height = SIZE;
    return { el: el, card: el.querySelector(".vd-card"), pan: el.querySelector(".vd-pic img"), art: el.querySelector(".vd-art"), canvas: c, ctx: c.getContext("2d"), sheet: null, asked: !el.dataset.look, shown: -1, x: 0 };
  });
  var section = deck.parentNode, head = section.querySelector(".vd-head"), wide = matchMedia("(min-width: 1100px)"); section.classList.add("vd-js");
  var active = -1, queued = false, seen = false, drag = null, moved = false, step = 1, lean = 0, playing = null;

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
      var c = cards.filter(function (x) { return !x.asked; }).sort(function (p, q) { return Math.abs(cards.indexOf(p) - active) - Math.abs(cards.indexOf(q) - active); })[0];
      if (!c) return; c.asked = busy = true;
      fetch("/media/deck-" + c.el.dataset.look + "-turn.webp").then(function (r) { if (!r.ok) throw r.status; return r.blob(); }).then(createImageBitmap).then(function (bmp) {
        c.sheet = bmp; c.shown = -1; c.fresh = true; ask();
      }).catch(function () { }).then(function () { busy = false; next(); });
    }, 160);
  }
  function paint() {
    queued = false;
    var mid = track.scrollLeft + track.clientWidth / 2, best = 0;
    cards.forEach(function (c, i) { if (Math.abs(c.x - mid) < Math.abs(cards[best].x - mid)) best = i; });
    if (head) head.style.opacity = wide.matches ? Math.max(0, 1 - (mid - cards[0].x) / step * 8).toFixed(3) : 1;
    if (!calm.matches) cards.forEach(function (c, i) {
      var d = (c.x - mid) / step, k = Math.max(-1.6, Math.min(1.6, d)), a = Math.abs(k);
      if (Math.abs(d) > 3.2) return;
      c.card.style.transform = "translateX(" + (-k * 5).toFixed(2) + "%) rotateY(" + (-k * 20).toFixed(2) + "deg) scale(" + (1 - a * 0.13).toFixed(4) + ")";
      c.card.style.setProperty("--shade", Math.min(0.7, a * 0.42).toFixed(3));
      if (c.pan) c.pan.style.transform = "translateX(" + (k * 1.1 + (i === best ? lean * 0.2 : 0)).toFixed(2) + "%)"; // a picture of the video drifts inside its card
      if (c.sheet) {
        var f = Math.round(MID + k * MID + (i === best ? lean : 0)); f = Math.max(0, Math.min(FRAMES - 1, f));
        if (f !== c.shown) {
          var s = c.sheet.width / COLS; c.shown = f;
          c.ctx.clearRect(0, 0, SIZE, SIZE);
          c.ctx.drawImage(c.sheet, (f % COLS) * s, Math.floor(f / COLS) * s, s, s, 0, 0, SIZE, SIZE);
          if (c.fresh) { c.fresh = false; c.art.appendChild(c.canvas); }
        }
      }
    });
    if (best !== active) {
      active = best;
      cards.forEach(function (c, i) { c.el.classList.toggle("is-on", i === active); dots[i].setAttribute("aria-current", i === active ? "true" : "false"); });
      steps[0].disabled = active === 0; steps[1].disabled = active === cards.length - 1;
    }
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
