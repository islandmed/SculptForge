// After-download membership card (website/download-card.js): shows on a desktop download click, in view and over nothing,
// X and Esc close it, once per browser (once per page load where storage throws), the download link and the download are
// untouched, and every language has its own words and support page. Serves website/ locally; GitHub is answered locally.
// The home page and install guide are checked twice: as committed, and as deployed (the links renamed to the versioned
// files by tools/release/site_download_names.py, which the committed pages never show).
// Usage: node tools/brand/download_card_check.mjs    (SHOTS=<dir>: also write screenshots, en + de, desktop + 390 px)
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { pathToFileURL } from 'node:url';

const root = path.resolve('website');
const pmjs = process.env.PLAYWRIGHT_MJS || path.join(process.env.HOME, '.local/share/mise/installs/npm-playwright/latest/node_modules/playwright/index.mjs');
const { chromium } = await import(pathToFileURL(pmjs).href);
const types = { '.html': 'text/html; charset=utf-8', '.css': 'text/css', '.js': 'text/javascript; charset=utf-8', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.jpg': 'image/jpeg', '.webp': 'image/webp', '.avif': 'image/avif', '.ttf': 'font/ttf', '.woff2': 'font/woff2' };
// The deploy's own rewrite, over one page (with the test assets of a release).
const RENAME = `import sys, pathlib
sys.path.insert(0, "tools/release")
import site_download_names as s
assets = pathlib.Path("tests/data/beta_release_assets.txt").read_text().split()
sys.stdout.write(s.rewrite(sys.stdin.read(), {"app": ("v9.9.9", assets)}))`;
let deployed = false;
const server = http.createServer((req, res) => {
  let u = decodeURIComponent(req.url.split('?')[0]); if (u.endsWith('/')) u += 'index.html';
  const f = path.join(root, u);
  if (!f.startsWith(root) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) { res.writeHead(404); return res.end(); }
  res.writeHead(200, { 'content-type': types[path.extname(f)] || 'application/octet-stream' });
  if (deployed && f.endsWith('.html')) return res.end(execFileSync('python3', ['-I', '-B', '-c', RENAME], { input: fs.readFileSync(f), maxBuffer: 1 << 26 }));
  fs.createReadStream(f).pipe(res);
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const base = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || '/usr/bin/chromium' });
const shots = process.env.SHOTS;
const TITLE = "Your download is starting. It's free, and it stays free.";
const ASSET = 'a[href*="/releases/latest/download/"], a[href*="/releases/download/"]';
const WIN = 'a.dl[href*="SculptForge-"][href$="-setup.exe"], a.dl[href$="-windows-x86_64.exe"]';
let bad = 0;
const fail = (m) => { bad++; console.error('download_card_check: ' + m); };

async function open(p, { width = 1440, height = 900, init, locale = 'en-US' } = {}) {
  const ctx = await browser.newContext({ viewport: { width, height }, locale });
  const page = await ctx.newPage();
  page.on('pageerror', (e) => fail(`${p}: script error ${e.message}`));
  await page.route(/^(?!http:\/\/127\.0\.0\.1).*/, (r) => /\/releases\/(latest\/download|download\/v)/.test(r.request().url())
    ? r.fulfill({ status: 200, headers: { 'content-type': 'application/octet-stream', 'content-disposition': 'attachment; filename="x.bin"' }, body: 'x' })
    : r.abort());
  if (init) await page.addInitScript(init);
  await page.goto(base + p, { waitUntil: 'load' });
  return { ctx, page };
}
const cards = (page) => page.locator('.sf-dl-card').count();
// Click a download button the way a visitor does (scrolled into view first), and wait for the download it starts.
async function download(page, selector, what) {
  const link = page.locator(selector).filter({ visible: true }).first();
  await link.scrollIntoViewIfNeeded();
  const href = await link.getAttribute('href');
  const [got] = await Promise.all([page.waitForEvent('download', { timeout: 5000 }).catch(() => null), link.click()]);
  if (!got || got.url() !== href) fail(`${what}: the download did not start from ${href}`);
  if (await link.getAttribute('href') !== href) fail(`${what}: the download href changed`);
  await page.waitForTimeout(400); // (the fade)
  return link;
}
async function seenAndClear(page, what) {
  if (await cards(page) !== 1) return fail(`${what}: ${await cards(page)} cards, want 1`);
  const r = await page.evaluate((sel) => {
    const c = document.querySelector('.sf-dl-card').getBoundingClientRect();
    const hit = [...document.querySelectorAll(sel)].filter((a) => { const b = a.getBoundingClientRect(); return b.width && b.left < c.right && c.left < b.right && b.top < c.bottom && c.top < b.bottom; });
    return { top: c.top, bottom: c.bottom, left: c.left, right: c.right, h: innerHeight, w: document.documentElement.clientWidth, over: hit.length, scroll: document.documentElement.scrollWidth };
  }, ASSET);
  if (r.top < -1 || r.bottom > r.h + 1) fail(`${what}: card not in view (${Math.round(r.top)}..${Math.round(r.bottom)} of ${r.h})`);
  if (r.left < 15 || r.right > r.w - 15 || r.scroll > r.w) fail(`${what}: card too close to an edge or the page scrolls sideways`);
  if (r.over) fail(`${what}: card covers ${r.over} download button(s)`);
}

{ // home page: shows, X closes, not again, not after a reload either
  const { ctx, page } = await open('/index.html');
  if (await cards(page)) fail('card before any click');
  for (const sel of ['a[href$="/releases/latest"]', 'a[href$="/SculptForge/releases"]', '#android']) { // no release file: no card
    await page.evaluate((s) => { const a = document.querySelector(s); a.addEventListener('click', (e) => e.preventDefault()); a.click(); }, sel);
    await page.waitForTimeout(50);
    if (await cards(page)) fail(`card after ${sel}`);
  }
  await download(page, WIN, 'first click');
  await seenAndClear(page, 'first click');
  const text = await page.locator('.sf-dl-card').innerText();
  for (const want of [TITLE, '$5 a month, or $48 a year', 'See what members get →']) if (!text.includes(want)) fail(`card lacks "${want}"`);
  const to = await page.locator('.sf-dl-card a').evaluate((a) => a.href);
  if (to !== `${base}/support.html?utm_source=site&utm_medium=after-download&utm_campaign=after-download`) fail(`card link is ${to}`);
  if (shots) await page.screenshot({ path: path.join(shots, 'en-desktop.png') });
  await page.getByRole('button', { name: 'Close', exact: true }).click();
  if (await cards(page)) fail('X did not close');
  await download(page, WIN, 'second click');
  if (await cards(page)) fail('card shown a second time');
  await page.reload({ waitUntil: 'load' });
  await download(page, WIN, 'after reload');
  if (await cards(page)) fail('card shown again after a reload');
  await ctx.close();
}
{ // Esc closes; the hero/picker buttons at the top work too
  const { ctx, page } = await open('/index.html');
  await download(page, '.ha-picker .plat[data-os="macos"]', 'picker');
  await seenAndClear(page, 'picker');
  await page.keyboard.press('Escape');
  if (await cards(page)) fail('Esc did not close');
  await ctx.close();
}
{ // storage that throws: once per page load
  const { ctx, page } = await open('/index.html', { init: () => { Storage.prototype.getItem = Storage.prototype.setItem = () => { throw new Error('no storage'); }; } });
  await download(page, WIN, 'no storage');
  if (await cards(page) !== 1) fail('no storage: card not shown');
  await page.keyboard.press('Escape');
  await download(page, WIN, 'no storage, second click');
  if (await cards(page)) fail('no storage: shown twice in one page load');
  await ctx.close();
}
// phones: the clicked button's card is in view, over nothing
for (const sel of [WIN, '.ha-row .plat[data-os="windows"]', '#dl-main', 'a.dl[href*="sculptforge_bridge"]']) {
  const { ctx, page } = await open('/index.html', { width: 390, height: 780 });
  await download(page, sel, '390 ' + sel);
  await seenAndClear(page, '390 ' + sel);
  if (shots && sel === WIN) await page.screenshot({ path: path.join(shots, 'en-390.png') });
  await ctx.close();
}
for (const lang of ['de', 'es', 'fr', 'it', 'pt-BR', 'ja', 'ko', 'ru', 'zh-Hans', 'zh-Hant']) {
  for (const [width, height, size] of [[1440, 900, 'desktop'], [390, 780, '390']]) {
    const { ctx, page } = await open(`/${lang}/index.html`, { width, height, locale: lang });
    await download(page, WIN, `${lang} ${size}`);
    await seenAndClear(page, `${lang} ${size}`);
    const text = await page.locator('.sf-dl-card').innerText();
    if (/download is starting|Members fund|what members get/i.test(text)) fail(`${lang}: card still in English`);
    if (await page.locator('.sf-dl-card button').getAttribute('aria-label') === 'Close') fail(`${lang}: Close still in English`);
    const to = await page.locator('.sf-dl-card a').evaluate((a) => new URL(a.href).pathname);
    if (to !== `/${lang}/support.html`) fail(`${lang}: card link goes to ${to}`);
    if (shots && lang === 'de') await page.screenshot({ path: path.join(shots, `de-${size}.png`) });
    await ctx.close();
  }
}
for (const [width, height, size] of [[1440, 900, 'desktop'], [390, 780, '390']]) { // the install guide: the same script
  const { ctx, page } = await open('/guide/installing.html', { width, height });
  await download(page, ASSET, 'guide ' + size);
  await seenAndClear(page, 'guide ' + size);
  const to = await page.locator('.sf-dl-card a').evaluate((a) => new URL(a.href).pathname);
  if (to !== '/support.html') fail(`guide: card link goes to ${to}`);
  if (shots) await page.screenshot({ path: path.join(shots, `guide-${size}.png`) });
  await ctx.close();
}
deployed = true; // what visitors get: versioned file names
for (const [at, sel] of [['/index.html', WIN], ['/index.html', '.ha-picker .plat[data-os="linux"]'], ['/index.html', 'a.dl[href*="sculptforge_bridge"]'], ['/ja/index.html', WIN], ['/guide/installing.html', ASSET]]) {
  const { ctx, page } = await open(at);
  const link = await download(page, sel, `deployed ${at} ${sel}`);
  if (!/\/releases\/download\/v9\.9\.9\//.test(await link.getAttribute('href'))) fail(`deployed ${at}: the test did not rename ${sel}`);
  await seenAndClear(page, `deployed ${at} ${sel}`);
  await ctx.close();
}
await browser.close(); server.close();
if (bad) { console.error(`download_card_check: ${bad} problem(s)`); process.exit(1); }
console.log('download_card_check: ok');
