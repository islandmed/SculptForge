// Private creator statement (site lane). The page ships only AES-GCM ciphertext; this opens it in memory with the passcode the creator
// was sent on another channel. PBKDF2-SHA256 (>= 600000 rounds, random salt) -> AES-256-GCM key; the token in the path is the
// authenticated data, so a ciphertext copied to another path will not open. Nothing is stored: no cookie, no browser storage, nothing in the URL, no network.
"use strict";
const MIN_ITER = 600000;
const b64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
const normPass = (s) => String(s).toUpperCase().replace(/[^A-Z2-7]/g, "");

function tokenFromPath(p) {
  const parts = p.split("/").filter((x) => x && x !== "index.html");
  return parts[parts.length - 1] || "";
}

async function decryptBlob(blob, token, passcode, subtle) {
  subtle = subtle || globalThis.crypto.subtle;
  if (!blob || blob.v !== 1 || blob.kdf !== "PBKDF2-SHA256" || !(blob.i >= MIN_ITER)) throw new Error("format");
  const enc = new TextEncoder();
  const base = await subtle.importKey("raw", enc.encode(normPass(passcode)), "PBKDF2", false, ["deriveKey"]);
  const key = await subtle.deriveKey({ name: "PBKDF2", hash: "SHA-256", salt: b64(blob.salt), iterations: blob.i },
    base, { name: "AES-GCM", length: 256 }, false, ["decrypt"]);
  const pt = await subtle.decrypt({ name: "AES-GCM", iv: b64(blob.iv), additionalData: enc.encode(token) }, key, b64(blob.ct));
  return JSON.parse(new TextDecoder().decode(pt));
}

const usd = (cents) => "$" + (Number(cents) / 100).toFixed(2);

function render(d, doc) {
  const set = (id, text) => { doc.getElementById(id).textContent = String(text); };
  set("who", d.name ? d.name : "your");
  set("asof", d.as_of);
  set("signups", d.signups);
  set("paying", d.paying);
  set("earned", usd(d.earned_cents));
  set("paid", usd(d.paid_cents));
  set("owed", usd(d.owed_cents));
  set("next", d.next_payout);
  set("rate", d.rate_pct);
  set("minpay", usd(d.min_pay_cents));
  set("contact", d.contact);
}

function init(doc) {
  const box = doc.getElementById("blob");
  const form = doc.getElementById("unlock");
  const pass = doc.getElementById("pass");
  const msg = doc.getElementById("msg");
  const token = tokenFromPath(doc.location.pathname);
  const show = (open) => {
    doc.getElementById("locked").hidden = open;
    doc.getElementById("statement").hidden = !open;
    if (!open) pass.focus();
  };
  doc.getElementById("showpass").addEventListener("change", (e) => { pass.type = e.target.checked ? "text" : "password"; });
  doc.getElementById("lock").addEventListener("click", () => {
    doc.querySelectorAll("[data-fill]").forEach((el) => { el.textContent = ""; });
    pass.value = ""; msg.textContent = ""; show(false);
  });
  form.addEventListener("submit", async (e) => {
    e.preventDefault();
    msg.textContent = "Opening...";
    try {
      const data = await decryptBlob(JSON.parse(box.dataset.blob), token, pass.value);
      render(data, doc);
      pass.value = ""; msg.textContent = ""; show(true);
    } catch (err) {
      msg.textContent = "That passcode did not open the statement. Check it and try again (letters and numbers, dashes optional).";
    }
  });
}

// GitHub Pages cannot send frame-ancestors (it is ignored in a meta tag): refuse to show inside another page instead.
if (typeof document !== "undefined") {
  if (window.top !== window.self) document.documentElement.hidden = true; else init(document);
}
if (typeof module !== "undefined") module.exports = { decryptBlob, tokenFromPath, normPass, MIN_ITER };
