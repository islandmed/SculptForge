// The language choice on the landing pages (tools/brand/site_i18n.py): a first visit goes to the browser's language with
// query and hash kept, a picked language is remembered, a /<lang>/ address is never redirected, and a translated page
// loads everything an English one does (images, styles, the live data files).
// Usage: node tools/brand/site_i18n_check.mjs    (needs playwright (PLAYWRIGHT_MJS) and chromium (CHROMIUM))
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const root = path.resolve('website');
const pmjs = process.env.PLAYWRIGHT_MJS || path.join(process.env.HOME, '.local/share/mise/installs/npm-playwright/latest/node_modules/playwright/index.mjs');
const { chromium } = await import(pathToFileURL(pmjs).href);
const types = { '.html': 'text/html; charset=utf-8', '.css': 'text/css', '.js': 'text/javascript', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.jpg': 'image/jpeg', '.webp': 'image/webp', '.avif': 'image/avif', '.ttf': 'font/ttf', '.mp4': 'video/mp4', '.webm': 'video/webm' };
const server = http.createServer((req, res) => {
  let u = decodeURIComponent(req.url.split('?')[0]); if (u.endsWith('/')) u += 'index.html';
  const f = path.join(root, u);
  if (!f.startsWith(root) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) { res.writeHead(404); return res.end(); }
  res.writeHead(200, { 'content-type': types[path.extname(f)] || 'application/octet-stream' }); fs.createReadStream(f).pipe(res);
});
await new Promise(r => server.listen(0, '127.0.0.1', r));
const base = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || '/usr/bin/chromium', args: ['--no-sandbox'] });
let failed = 0;
const expect = (what, got, want) => { if (got !== want) { failed++; console.error(`site i18n: ${what}: got ${got}, want ${want}`); } };

async function open(locale, fn) {
  const context = await browser.newContext({ locale, reducedMotion: 'reduce' });
  await context.route((url) => !url.href.startsWith(base), (route) => route.abort());
  const page = await context.newPage();
  const bad = [];
  page.on('response', (r) => { if (r.status() >= 400 && !r.url().includes('members-live')) bad.push(r.url().slice(base.length)); });
  page.on('pageerror', (e) => bad.push(String(e)));
  await fn(page, bad);
  await context.close();
}
const go = async (page, url) => { await page.goto(base + url, { waitUntil: 'load' }); await page.waitForTimeout(150); return page.url().slice(base.length); };

for (const [locale, want] of [['de-DE', '/de/'], ['ja', '/ja/'], ['pt-PT', '/pt-BR/'], ['zh-CN', '/zh-Hans/'], ['zh-TW', '/zh-Hant/'], ['zh-HK', '/zh-Hant/'], ['en-US', '/'], ['sv-SE', '/']])
  await open(locale, async (page) => expect(`first visit, ${locale}`, await go(page, '/'), want));
await open('de-DE', async (page) => {
  expect('query and hash kept', await go(page, '/support.html?utm_campaign=a-1&ref=ab12cd#requests'), '/de/support.html?utm_campaign=a-1&ref=ab12cd#requests');
});
await open('fr-FR', async (page) => expect('a /<lang>/ address stays', await go(page, '/ru/why.html'), '/ru/why.html'));
await open('de-DE', async (page) => {
  await go(page, '/why.html');
  await page.locator('.lang-menu summary').click();
  await page.locator('.lang-menu a[data-sf-lang="en"]').click();
  await page.waitForLoadState('load'); await page.waitForTimeout(150);
  expect('English picked stays', page.url().slice(base.length), '/why.html');
  expect('English remembered', await go(page, '/ai.html'), '/ai.html');
  await page.locator('.lang-row a[data-sf-lang="ko"]').click();
  await page.waitForLoadState('load');
  expect('footer pick', page.url().slice(base.length), '/ko/ai.html');
  expect('picked language on the next English page', await go(page, '/community.html'), '/ko/community.html');
});
// One panel at a time: the language list and the site menu never sit on top of each other.
await open('en-US', async (page) => {
  await go(page, '/de/why.html');
  await page.locator('.nav-toggle').click();
  await page.locator('.lang-menu summary').click();
  expect('language list closes the site menu', await page.locator('#site-menu').isVisible(), false);
  await page.locator('.nav-toggle').click();
  expect('site menu closes the language list', await page.locator('.lang-menu ul').isVisible(), false);
  await page.locator('.lang-menu summary').click();
  await page.keyboard.press('Escape');
  expect('Escape closes the language list', await page.locator('.lang-menu ul').isVisible(), false);
});
for (const lang of ['de', 'ja']) // one Latin, one CJK: every language comes from the same generator; the edge check loads them all
  for (const name of ['', 'why.html', 'community.html', 'ai.html', 'support.html'])
    await open('en-US', async (page, bad) => {
      await go(page, `/${lang}/${name}`);
      await page.evaluate(async () => { for (let y = 0; y < document.body.scrollHeight; y += 600) { window.scrollTo(0, y); await new Promise((r) => setTimeout(r, 20)); } });
      await page.waitForTimeout(150);
      expect(`/${lang}/${name} loads everything`, bad.join(' '), '');
      expect(`/${lang}/${name} lang`, await page.evaluate(() => document.documentElement.lang), lang);
    });

await open('en-US', async (page, bad) => {
  await go(page, '/de/support.html?thanks=1');
  expect('thank-you view', await page.locator('#thanks-view').isVisible(), true);
  expect('thank-you title translated', (await page.title()) !== 'Thank you - SculptForge', true);
  expect('thank-you page errors', bad.join(' '), '');
});

await browser.close();
server.close();
if (failed) process.exit(1);
console.log('site i18n: language choice and translated pages ok');
