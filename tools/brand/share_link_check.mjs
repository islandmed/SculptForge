// Share-link check (member share links, 11-28): ?ref=<6 letters/digits> is remembered for 30 days in local storage and tags the
// membership checkout as client_reference_id=ref-<code>; a malformed ref is ignored; a stored code expires after 30 days;
// utm_campaign on the visit wins; no ref = "site". Serves website/ locally. Usage: node tools/brand/share_link_check.mjs
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const root = path.resolve('website');
const pmjs = process.env.PLAYWRIGHT_MJS || path.join(process.env.HOME, '.local/share/mise/installs/npm-playwright/latest/node_modules/playwright/index.mjs');
const { chromium } = await import(pathToFileURL(pmjs).href);
const types = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.jpg': 'image/jpeg', '.webp': 'image/webp', '.woff2': 'font/woff2' };
const server = http.createServer((req, res) => {
  let u = decodeURIComponent(req.url.split('?')[0]); if (u.endsWith('/')) u += 'index.html';
  const f = path.join(root, u);
  if (!f.startsWith(root) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) { res.writeHead(404); return res.end(); }
  res.writeHead(200, { 'content-type': types[path.extname(f)] || 'application/octet-stream' }); fs.createReadStream(f).pipe(res);
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const base = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || '/usr/bin/chromium' });
let bad = 0;
const fail = (m) => { bad++; console.error('share_link_check: ' + m); };
const tags = async (page) => page.$$eval('a[href^="https://buy.stripe.com/"]', (as) => [...new Set(as.map((a) => new URL(a.href).searchParams.get('client_reference_id')))]);
const visit = async (page, p) => { await page.route(/^(?!http:\/\/127\.0\.0\.1).*/, (r) => r.abort()); await page.goto(base + p, { waitUntil: 'load' }); await page.waitForTimeout(150); return tags(page); };
const expect = (what, got, want) => { if (JSON.stringify(got) !== JSON.stringify([want])) fail(`${what}: got ${JSON.stringify(got)}, want ${want}`); };

{ // a fresh browser: no ref
  const ctx = await browser.newContext(); const page = await ctx.newPage();
  expect('no ref', await visit(page, '/support.html'), 'site');
  expect('good ref', await visit(page, '/support.html?ref=ab12cd'), 'ref-ab12cd');
  await visit(page, '/index.html'); // another page in between: the code stays in this browser
  expect('remembered across pages', await visit(page, '/support.html'), 'ref-ab12cd');
  expect('utm_campaign wins', await visit(page, '/support.html?utm_campaign=app-launch-a'), 'app-launch-a');
  expect('a share code beats the download card', await visit(page, '/support.html?utm_campaign=after-download'), 'ref-ab12cd');
  await page.evaluate(() => localStorage.setItem('sf-share', JSON.stringify({ c: 'ab12cd', t: Date.now() - 31 * 864e5 })));
  expect('expired after 30 days', await visit(page, '/support.html'), 'site');
  if (await page.evaluate(() => localStorage.getItem('sf-share'))) fail('expired code left in storage');
  await ctx.close();
}
for (const badRef of ['abc', 'ab12cd7', 'AB-2cd', '"><x>', '%00%00%00%00%00%00']) { // malformed: ignored, nothing stored
  const ctx = await browser.newContext(); const page = await ctx.newPage();
  expect('bad ref ' + badRef, await visit(page, '/support.html?ref=' + encodeURIComponent(badRef)), 'site');
  if (await page.evaluate(() => localStorage.getItem('sf-share'))) fail('stored a malformed ref: ' + badRef);
  await ctx.close();
}
{ // no share code: the download card's tag counts
  const ctx = await browser.newContext(); const page = await ctx.newPage();
  expect('download card, no ref', await visit(page, '/support.html?utm_campaign=after-download'), 'after-download');
  await ctx.close();
}
await browser.close(); server.close();
if (bad) { console.error(`share_link_check: ${bad} problem(s)`); process.exit(1); }
console.log('share_link_check: ok');
