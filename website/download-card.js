// SculptForge website: the membership card shown after a desktop download click (a two-week test from 2026-12-14).
// One script for every page that links the release files. Shown once per browser; nothing is sent anywhere, and the
// download link is left alone. Without JavaScript the page is as before. Strings go through sft(), so
// tools/brand/site_i18n.py translates them for the pages in other languages.
(function () {
  var KEY = "sf-dl-card", shown = false;
  // (a page one folder down says where the support page is: data-support="../support.html")
  var support = (document.currentScript && document.currentScript.getAttribute("data-support")) || "support.html";
  var sft = window.sft || function (s) { return s; };
  // A release file: the pages say releases/latest/download/..., and the deploy renames that to the versioned file
  // (releases/download/v1.2.3/..., tools/release/site_download_names.py). Both count.
  var FILES = /^https:\/\/github\.com\/islandmed\/SculptForge\/releases\/(latest\/download|download\/(blender-|maya-)?v\d[\w.-]*)\//;
  var CSS = "aside.sf-dl-card{position:relative;box-sizing:border-box;grid-column:1/-1;width:100%;max-width:720px;margin:14px auto 18px;scroll-margin:80px 0 16px;" +
    "padding:20px 22px 16px;text-align:left;background:var(--panel,#1b1b21);color:var(--text,#ececf1);border:1px solid rgba(242,140,60,.55);" +
    "border-radius:16px;box-shadow:0 14px 40px rgba(0,0,0,.45);animation:sf-dl-fade .3s ease-out}" +
    "aside.sf-dl-card p{margin:0 0 6px;font-size:1rem;line-height:1.55;color:var(--muted,#a3a3ad)}" +
    "aside.sf-dl-card p.sf-dl-title{padding-right:36px;font-size:1.15rem;font-weight:600;line-height:1.4;color:var(--text,#ececf1)}" +
    "aside.sf-dl-card a{display:inline-block;padding:8px 0;font-weight:600;color:var(--accent,#f28c3c)}" +
    "aside.sf-dl-card button{position:absolute;top:8px;right:8px;width:44px;height:44px;padding:0;border:0;border-radius:10px;" +
    "background:none;color:var(--muted,#a3a3ad);font:400 1.6rem/1 system-ui,sans-serif;cursor:pointer}" +
    "aside.sf-dl-card button:hover{color:var(--text,#ececf1);background:rgba(255,255,255,.07)}" +
    "@keyframes sf-dl-fade{from{opacity:0}}@media (prefers-reduced-motion:reduce){aside.sf-dl-card{animation:none}}";

  function seen() {
    if (shown) return true;
    try { return localStorage.getItem(KEY) === "1"; } catch (e) { return false; } // (no storage: once per page load)
  }

  function add(parent, tag, text) {
    var n = document.createElement(tag);
    if (text) n.textContent = text;
    parent.appendChild(n);
    return n;
  }

  function inView(card) {
    var r = card.getBoundingClientRect(), bar = document.querySelector("header.nav");
    return r.top >= (bar ? Math.max(0, bar.getBoundingClientRect().bottom) : 0) && r.bottom <= window.innerHeight;
  }

  // After the clicked link's group of downloads; where the group is too tall for that to be seen (phones), right
  // under the clicked button's row; a last small scroll if it is still outside the window. It covers nothing.
  function place(card, link) {
    var group = link.closest(".downloads, .plat-row, .ctas, .table-wrap") || link.closest("p, ul, ol") || link;
    group.after(card);
    if (!inView(card) && group.matches(".downloads, .plat-row")) {
      var last = link;
      Array.prototype.forEach.call(group.children, function (k) { if (k !== card && k.offsetTop === link.offsetTop) last = k; });
      last.after(card);
    }
    if (!inView(card)) card.scrollIntoView({ block: "nearest", behavior: "instant" });
  }

  function show(link) {
    add(document.head, "style", CSS);
    var card = document.createElement("aside"), x = add(card, "button", "×");
    card.className = "sf-dl-card";
    card.setAttribute("aria-labelledby", "sf-dl-t");
    x.type = "button";
    x.setAttribute("aria-label", sft("Close"));
    var title = add(card, "p", sft("Your download is starting. It's free, and it stays free."));
    title.className = "sf-dl-title";
    title.id = "sf-dl-t";
    add(card, "p", sft("Members fund the work. $5 a month, or $48 a year: you get a vote on what is built next."));
    add(card, "a", sft("See what members get →")).href = support + "?utm_source=site&utm_medium=after-download&utm_campaign=after-download";

    function close() {
      var held = card.contains(document.activeElement);
      card.remove();
      document.removeEventListener("keydown", esc);
      if (held) link.focus({ preventScroll: true });
    }
    function esc(e) { if (e.key === "Escape" && !e.defaultPrevented) close(); } // (not an Esc that closed a menu)
    x.addEventListener("click", close);
    document.addEventListener("keydown", esc);
    place(card, link);
  }

  document.addEventListener("click", function (e) {
    var link = e.target.closest && e.target.closest("a[href]");
    if (!link || !FILES.test(link.getAttribute("href")) || e.defaultPrevented || seen()) return;
    shown = true;
    try { localStorage.setItem(KEY, "1"); } catch (x) { }
    setTimeout(function () { show(link); }, 0); // (after the browser has taken the click: the download is never held up)
  });
})();
