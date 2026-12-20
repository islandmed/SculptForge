// SculptForge website: motion and the user guide's interactions. No frameworks; visits and download clicks are
// counted anonymously with GoatCounter (no cookies, no personal data).
// - Sections, cards, screenshots and videos rise into place as they scroll into view (staggered in rows).
// - A scroll progress bar; page-to-page transitions (style.css, View Transitions API) slide in the direction
//   you're reading.
// - Guide pages: swipe (touch) or the arrow keys for the previous / next chapter, the contents drawer on
//   phones, search, copy buttons on code and a full-size view of screenshots.
// - A site menu button when the header links don't fit.
// Everything respects "reduce motion" and works as plain links without JavaScript.
(() => {
  const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
  const phone = () => matchMedia("(max-width: 620px)").matches;
  const guide = document.body.classList.contains("guide-page");

  // --- Page transitions: tell the next page which way we went (forward / back) ---
  const go = (href, dir) => {
    try { sessionStorage.setItem("sf-vt", dir); } catch (e) { /* private mode */ }
    location.href = href;
  };
  addEventListener("pagereveal", (e) => {
    let dir = "";
    try { dir = sessionStorage.getItem("sf-vt") || ""; sessionStorage.removeItem("sf-vt"); } catch (err) { /* */ }
    if (e.viewTransition && dir) e.viewTransition.types.add(dir);
  });
  document.addEventListener("click", (e) => {
    const a = e.target.closest("a[rel=prev], a[rel=next]");
    if (a && !e.metaKey && !e.ctrlKey && !e.shiftKey && e.button === 0) {
      e.preventDefault();
      go(a.href, a.rel === "prev" ? "back" : "forward");
    }
  });

  // --- Scroll progress (CSS scroll timelines where supported, otherwise this) ---
  const bar = document.querySelector(".scroll-progress");
  if (bar && !CSS.supports("animation-timeline: scroll()")) {
    let queued = false;
    const update = () => {
      queued = false;
      const max = document.documentElement.scrollHeight - innerHeight;
      bar.style.transform = `scaleX(${max > 0 ? Math.min(1, scrollY / max) : 0})`;
      document.body.classList.toggle("scrolled", scrollY > 8);
    };
    addEventListener("scroll", () => { if (!queued) { queued = true; requestAnimationFrame(update); } }, { passive: true });
    update();
  }

  // --- Reveal on scroll ---
  if (!still && "IntersectionObserver" in window) {
    const selector = guide
      ? ".guide-article figure, .guide-article .table-wrap, .guide-article .callout, .guide-article .code-block, .pager a"
      : ".section h2, .section-lede, .card, .demo, .two-col > div, .dl, .faq details, .spec, .vfx-points li, " +
        ".vfx-code, .steps > *, .brush, .platform-strip";
    const items = [...document.querySelectorAll(selector)].filter((el) => {
      const r = el.getBoundingClientRect();
      return r.top > innerHeight * 0.9; // what's already on screen stays put
    });
    const reveal = new IntersectionObserver((entries) => {
      for (const e of entries) {
        if (!e.isIntersecting) continue;
        e.target.classList.add("shown");
        reveal.unobserve(e.target);
      }
    }, { rootMargin: "0px 0px -6% 0px", threshold: 0.08 });
    // Siblings in a row arrive one after another (not in the phone's swipe rows).
    const order = new Map();
    for (const el of items) {
      const n = order.get(el.parentElement) || 0;
      order.set(el.parentElement, n + 1);
      el.style.setProperty("--reveal-delay", `${Math.min(n % 4, 3) * 70}ms`);
      el.classList.add(el.matches("figure, .demo, .vfx-code") ? "reveal-media" : "reveal");
      reveal.observe(el);
    }
  }

  // --- Site menu: the bar keeps Support, Download and the social icons; every other link in the nav moves into a panel
  // behind the menu button, on every width (one menu, built from the links in the page's own nav, so the two cannot drift).
  // On a phone the social icons go into the panel too (style.css). Without this script the nav stays a plain row of links. ---
  const siteHeader = document.querySelector(".nav");
  const mainNav = siteHeader?.querySelector("nav");
  const btn = mainNav?.querySelector(".nav-toggle");
  if (siteHeader && mainNav && btn) {
    const brand = siteHeader.querySelector(".brand");
    if (!brand.hasAttribute("aria-label")) brand.setAttribute("aria-label", brand.textContent.trim() || "SculptForge");
    const menu = document.createElement("div");
    menu.className = "nav-menu";
    menu.id = "site-menu";
    menu.hidden = true;
    const outer = document.createElement("div");
    outer.className = "wrap";
    const panel = document.createElement("div");
    panel.className = "menu-panel";
    for (const a of mainNav.querySelectorAll(":scope > a:not(.nav-support):not(.nav-dl)")) panel.append(a.cloneNode(true));
    const social = document.createElement("div");
    social.className = "menu-social";
    for (const a of mainNav.querySelectorAll(".nav-social a")) social.append(a.cloneNode(true));
    panel.append(social);
    outer.append(panel);
    menu.append(outer);
    siteHeader.append(menu);
    const setOpen = (open, refocus) => {
      menu.hidden = !open;
      btn.setAttribute("aria-expanded", String(open));
      siteHeader.classList.toggle("menu-open", open);
      if (open) panel.querySelector("a")?.focus();
      else if (refocus) btn.focus();
    };
    btn.addEventListener("click", () => setOpen(menu.hidden));
    menu.addEventListener("click", (e) => { if (e.target.closest("a")) setOpen(false); });
    document.addEventListener("click", (e) => { if (!menu.hidden && !siteHeader.contains(e.target)) setOpen(false); });
    document.addEventListener("keydown", (e) => {
      if (e.key === "Escape" && !menu.hidden) { e.preventDefault(); setOpen(false, true); }
    });
    // Tabbing out of the bar and panel closes the panel.
    siteHeader.addEventListener("focusout", (e) => {
      if (!menu.hidden && e.relatedTarget && !siteHeader.contains(e.relatedTarget)) setOpen(false);
    });
  }

  // --- Download counts: GoatCounter (loaded beside this script) records which file was downloaded, so the
  // stats show downloads per platform next to the visits and the sites that sent them. GoatCounter keeps no campaign on
  // events, so a visit that arrived from a tagged link (an ad's utm_campaign) adds it to the event name: downloads per
  // ad, from this page view only (no cookie, no storage). ---
  const campaign = (new URLSearchParams(location.search).get("utm_campaign") || "")
    .toLowerCase().replace(/[^a-z0-9_-]/g, "").slice(0, 40);
  document.addEventListener("click", (e) => {
    const a = e.target.closest('a[href*="github.com/islandmed/SculptForge/releases"]');
    if (!a || !window.goatcounter?.count) return;
    const file = a.href.split("/download/")[1] || "releases page";
    const title = a.innerText.replace(/\s+/g, " ").trim().slice(0, 60);
    window.goatcounter.count({ path: "download: " + file + (campaign ? " [" + campaign + "]" : ""), title, event: true });
  });

  // --- Memberships per ad: a visit that arrived from a tagged link carries its campaign into Stripe's checkout as
  // client_reference_id (onboarding reads it back), and the click is a GoatCounter event named for the tier and the
  // campaign. Current page view only: no cookie, no storage. A visit without a campaign is tagged "site", so the
  // tag is never empty and organic traffic is told apart from the links we post ourselves. ---
  const given = (new URLSearchParams(location.search).get("utm_campaign") || "")
    .toLowerCase().replace(/[^a-z0-9-]/g, "").slice(0, 200);
  // A member's share link (sculptforge.app/?ref=<6 letters/digits>, a random code that says nothing about the member) is
  // remembered in this browser's local storage for 30 days and tags the checkout as ref-<code>; the code only counts if
  // it is in the members' private list, so an invented one counts for nothing. The site sends it nowhere else. A tagged
  // link of ours (utm_campaign) on this visit wins over a stored code, except the after-download card's (download-card.js):
  // that link is on our own site, and a member whose share link brought the visitor keeps the credit.
  const shareCode = (() => {
    const ok = (c) => typeof c === "string" && /^[a-z0-9]{6}$/.test(c);
    try {
      const q = (new URLSearchParams(location.search).get("ref") || "").toLowerCase();
      if (ok(q)) { localStorage.setItem("sf-share", JSON.stringify({ c: q, t: Date.now() })); return q; }
      const v = JSON.parse(localStorage.getItem("sf-share") || "null");
      if (v && ok(v.c) && Date.now() - v.t < 30 * 864e5) return v.c;
      if (v) localStorage.removeItem("sf-share");
    } catch (e) { /* storage blocked: the visit simply isn't tagged */ }
    return "";
  })();
  const ref = (given === "after-download" && shareCode ? "" : given) || (shareCode ? "ref-" + shareCode : "site");
  const buy = 'a[href^="https://buy.stripe.com/"]';
  const tag = (u) => {
    if (!ref || !u) return u;
    const url = new URL(u, location.href);
    if (url.hostname !== "buy.stripe.com") return u;
    url.searchParams.set("client_reference_id", ref);
    return url.href;
  };
  // The visit's utm_* also ride along on links to the membership pages, so a home-page ad visitor who clicks
  // Membership or Studios keeps the tag (the URL is the only place it lives).
  const utm = [...new URLSearchParams(location.search)].filter(([k]) => /^utm_[a-z]+$/.test(k));
  const member = 'a[href*="support"], a[href*="studios"]';
  const carry = (a) => {
    if (!given || !a.href) return;
    const url = new URL(a.href, location.href);
    if (url.origin !== location.origin || !/\/(support|studios)(\.html)?$/.test(url.pathname)) return;
    utm.forEach(([k, v]) => { if (!url.searchParams.has(k)) url.searchParams.set(k, v.slice(0, 200)); });
    a.href = url.href;
  };
  {
    document.querySelectorAll(member).forEach(carry);
    document.querySelectorAll(buy).forEach((a) => {
      a.href = tag(a.href);
      if (a.dataset.yearly) a.dataset.yearly = tag(a.dataset.yearly);
      if (a.dataset.monthly) a.dataset.monthly = tag(a.dataset.monthly);
    });
    // A script that swaps the link later (support.html's monthly/yearly switch) can put an untagged one back: tag it
    // again as the visitor reaches for it.
    ["pointerdown", "click", "auxclick", "contextmenu"].forEach((type) => document.addEventListener(type, (e) => {
      const a = e.target.closest?.(buy);
      if (a) a.href = tag(a.href);
      const m = e.target.closest?.(member);
      if (m) carry(m);
    }, true));
  }
  document.addEventListener("click", (e) => {
    const a = e.target.closest(buy);
    if (!a || !window.goatcounter?.count) return;
    const tier = a.hasAttribute("data-member-link") ? "member" : "studio"; // every other buy link is a Studio plan
    window.goatcounter.count({ path: "checkout: " + tier + " [" + ref.slice(0, 40) + "]",
      title: a.innerText.replace(/\s+/g, " ").trim().slice(0, 60), event: true });
  });

  if (!guide) return;

  // --- Contents drawer (phones and tablets) ---
  const toggle = document.querySelector(".toc-toggle");
  const panel = document.getElementById("guide-toc");
  if (toggle && panel) {
    toggle.addEventListener("click", () => {
      const open = toggle.getAttribute("aria-expanded") !== "true";
      toggle.setAttribute("aria-expanded", String(open));
      panel.classList.toggle("open", open);
    });
    panel.addEventListener("click", (e) => {
      if (e.target.closest("a") && toggle.getAttribute("aria-expanded") === "true") toggle.click();
    });
  }

  // --- Previous / next chapter: arrow keys and swipes ---
  const prev = document.body.dataset.prev, next = document.body.dataset.next;
  document.addEventListener("keydown", (e) => {
    if (e.altKey || e.ctrlKey || e.metaKey || e.shiftKey || e.target.closest("input, textarea")) return;
    if (e.key === "ArrowLeft" && prev) go(prev, "back");
    if (e.key === "ArrowRight" && next) go(next, "forward");
  });
  const main = document.querySelector(".guide-main");
  if (main) {
    let x0 = 0, y0 = 0, t0 = 0, dx = 0, tracking = false, horizontal = false;
    main.addEventListener("touchstart", (e) => {
      if (e.touches.length !== 1 || e.target.closest(".table-wrap, .code-block, input")) return;
      tracking = true; horizontal = false; dx = 0;
      x0 = e.touches[0].clientX; y0 = e.touches[0].clientY; t0 = performance.now();
      main.style.transition = "none";
    }, { passive: true });
    main.addEventListener("touchmove", (e) => {
      if (!tracking) return;
      dx = e.touches[0].clientX - x0;
      const dy = e.touches[0].clientY - y0;
      if (!horizontal && Math.abs(dy) > 12 && Math.abs(dy) > Math.abs(dx)) { tracking = false; return; }
      if (Math.abs(dx) > 12 && Math.abs(dx) > Math.abs(dy) * 1.4) horizontal = true;
      if (horizontal && !still) {
        const edge = (dx > 0 && !prev) || (dx < 0 && !next) ? 0.12 : 0.35; // resist where there's no page
        main.style.transform = `translateX(${dx * edge}px)`;
        main.style.opacity = String(1 - Math.min(0.35, Math.abs(dx) / 900));
      }
    }, { passive: true });
    const settle = () => {
      main.style.transition = "transform 0.3s cubic-bezier(.2,.7,.2,1), opacity 0.3s";
      main.style.transform = "";
      main.style.opacity = "";
    };
    main.addEventListener("touchend", () => {
      if (!tracking) return;
      tracking = false;
      const fast = performance.now() - t0 < 700;
      const far = Math.abs(dx) > Math.min(110, innerWidth * 0.22);
      if (horizontal && (far || (fast && Math.abs(dx) > 60))) {
        if (dx < 0 && next) return go(next, "forward");
        if (dx > 0 && prev) return go(prev, "back");
      }
      settle();
    });
    main.addEventListener("touchcancel", () => { tracking = false; settle(); });
  }

  // --- Copy buttons on code ---
  for (const btn of document.querySelectorAll(".code-block .copy")) {
    btn.addEventListener("click", async () => {
      const code = btn.parentElement.querySelector("code").innerText;
      try { await navigator.clipboard.writeText(code); btn.textContent = "Copied"; }
      catch (e) { btn.textContent = "Select and copy"; }
      setTimeout(() => { btn.textContent = "Copy"; }, 1600);
    });
  }

  // --- Screenshots at full size (click; Esc or click again closes) ---
  document.addEventListener("click", (e) => {
    const a = e.target.closest("a.zoom");
    if (!a || phone()) return; // phones: the image already fills the width; pinch to zoom
    e.preventDefault();
    const box = document.createElement("div");
    box.className = "zoom-view";
    box.innerHTML = `<img src="${a.getAttribute("href")}" alt="">`;
    box.querySelector("img").alt = a.querySelector("img").alt;
    const close = () => { box.classList.remove("open"); setTimeout(() => box.remove(), still ? 0 : 220); };
    box.addEventListener("click", close);
    document.addEventListener("keydown", function esc(ev) {
      if (ev.key === "Escape") { close(); document.removeEventListener("keydown", esc); }
    });
    document.body.appendChild(box);
    requestAnimationFrame(() => box.classList.add("open"));
  });

  // --- Search (search-index.js: one entry per section) ---
  const q = document.getElementById("guide-q"), results = document.getElementById("guide-results");
  if (q && results) {
    const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
    const run = () => {
      const words = q.value.toLowerCase().split(/\s+/).filter(Boolean);
      const index = window.GUIDE_INDEX || [];
      if (!words.length) { results.hidden = true; results.innerHTML = ""; return; }
      const hits = [];
      for (const e of index) {
        const hay = (e.h + " " + e.t).toLowerCase();
        if (!words.every((w) => hay.includes(w))) continue;
        let score = 0;
        for (const w of words) {
          if (e.h.toLowerCase().includes(w)) score += 20;
          if (e.c.toLowerCase().includes(w)) score += 5;
          score += Math.min(10, hay.split(w).length - 1);
        }
        hits.push([score, e]);
      }
      hits.sort((a, b) => b[0] - a[0]);
      results.hidden = false;
      if (!hits.length) { results.innerHTML = `<p class="none">Nothing in the guide matches "${esc(q.value)}".</p>`; return; }
      results.innerHTML = hits.slice(0, 12).map(([, e]) => {
        const low = e.t.toLowerCase(), at = Math.max(0, low.indexOf(words[0]));
        let snip = e.t.slice(Math.max(0, at - 50), at + 90);
        snip = (at > 50 ? "..." : "") + esc(snip) + "...";
        for (const w of words) snip = snip.replace(new RegExp(w.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"), "gi"), (m) => `<mark>${m}</mark>`);
        const href = e.p + (e.a ? "#" + e.a : "");
        return `<a href="${href}"><span class="r-chapter">${esc(e.c)}</span><span class="r-section">${esc(e.h)}</span>` +
               `<span class="r-snip">${snip}</span></a>`;
      }).join("");
    };
    q.addEventListener("input", run);
    q.addEventListener("keydown", (e) => {
      if (e.key === "Escape") { q.value = ""; run(); }
      if (e.key === "Enter") { const first = results.querySelector("a"); if (first) location.href = first.href; }
    });
    document.addEventListener("keydown", (e) => {
      if (e.key === "/" && !e.target.closest("input, textarea")) {
        e.preventDefault();
        if (toggle && getComputedStyle(toggle).display !== "none" && toggle.getAttribute("aria-expanded") !== "true") toggle.click();
        q.focus();
      }
    });
  }

  // --- Highlight the section being read in "On this page" ---
  const links = [...document.querySelectorAll(".on-page a")];
  if (links.length && "IntersectionObserver" in window) {
    const byId = new Map(links.map((a) => [a.getAttribute("href").slice(1), a]));
    const spy = new IntersectionObserver((entries) => {
      for (const e of entries) {
        if (!e.isIntersecting) continue;
        for (const a of links) a.classList.remove("active");
        byId.get(e.target.id)?.classList.add("active");
      }
    }, { rootMargin: "-10% 0px -75% 0px" });
    for (const id of byId.keys()) { const h = document.getElementById(id); if (h) spy.observe(h); }
  }
})();
