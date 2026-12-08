#!/usr/bin/env python3
"""Where people come from, for the stats page (website/stats/where.json).

Runs locally on a systemd user timer (~/Work/.sf/systemd/where-stats-tick.sh), never in CI: the API keys stay on this
machine. Everything written is an aggregate count by country, referrer domain, campaign tag or platform: no IPs, no
per-person rows, nothing about members, payments or sign-ups.

  visitors  GoatCounter (read-only key): visits by country, referrer domains and campaign tags, last 30 days + all
            time; download-button clicks by platform. No key -> the visitors part is left out.
  installs  The app's daily update check of /latest.json, from Cloudflare's analytics (read-only token, "Zone
            Analytics: Read"): checks by country, last 7 days. No token -> the part is left out (nothing is estimated).
            The app does not send its version (user agent "SculptForge/0.1", no query string), so there is no
            per-version table: the page says so.

    python3 tools/where-stats.py --out website/stats/where.json [--sf ~/Work/.sf] [--dry-run]
    python3 tools/where-stats.py --self-test

Prints "updated" when where.json changed, "unchanged" otherwise (the tick pushes it with sitepush.sh).
"""
import argparse
import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from datetime import datetime, timedelta, timezone

GC = "https://sculptforge.goatcounter.com/api/v0"
CF_GRAPHQL = "https://api.cloudflare.com/client/v4/graphql"
CF_ZONES = "https://api.cloudflare.com/client/v4/zones"
DOMAIN = "sculptforge.app"
SINCE = "2025-06-01"  # before the first public page
TOP = 15
INSTALL_DAYS = 7
SELF_HOSTS = (DOMAIN, "sculptforge.goatcounter.com")
SLUG = re.compile(r"^[a-z0-9][a-z0-9._-]{0,39}$")
IPLIKE = re.compile(r"^[0-9.:\[\]]+$")
PLAIN = re.compile(r"^[A-Za-z0-9 ._-]{1,40}$")


def http_json(req, tries=2):
    """JSON of a request; one retry on a stray 404/5xx (GoatCounter does that now and then)."""
    for attempt in range(tries):
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                return json.load(r)
        except urllib.error.HTTPError as e:
            if attempt + 1 == tries or not (e.code == 404 or e.code >= 500):
                raise SystemExit(f"{req.full_url.split('?')[0]}: HTTP {e.code}")
            time.sleep(3)
        except (urllib.error.URLError, OSError, ValueError) as e:
            raise SystemExit(f"{req.full_url.split('?')[0]}: {e}")


class GoatCounter:
    def __init__(self, key):
        self.key, self.last = key, 0.0

    def get(self, path, **params):
        wait = 0.3 - (time.monotonic() - self.last)  # 4 requests a second at most
        if wait > 0:
            time.sleep(wait)
        req = urllib.request.Request(f"{GC}/{path}?" + urllib.parse.urlencode(params),
                                     headers={"Authorization": f"Bearer {self.key}", "Content-Type": "application/json"})
        try:
            return http_json(req)
        finally:
            self.last = time.monotonic()


# ---- classification (pure) -------------------------------------------------------------------------------------------

def platform_of(file):
    """Same buckets as the page's by-platform table, for a 'download: <file>' event."""
    f = file.lower()
    if "releases page" in f:
        return "Releases page"
    if "bridge" in f and f.endswith(".zip"):
        return "Bridge plug-in"
    if f.endswith(".txt") and "export" in f:
        return "Bridge plug-in"
    if "blender" in f:
        return "Blender add-on"
    if f.endswith(".apk") or "android" in f:
        return "Android"
    if "windows" in f or f.endswith((".exe", ".msi")):
        return "Windows"
    if "macos" in f or "darwin" in f or f.endswith(".dmg"):
        return "macOS"
    if f.endswith((".appimage", ".deb", ".rpm", ".tar.gz")) or "linux" in f:
        return "Linux"
    return "Other"


def referrer_domain(name):
    """Domain only (no path, query or scheme); '' for the site itself and for anything that isn't a plain host."""
    n = name.strip().lower()
    n = re.sub(r"^[a-z][a-z0-9+.-]*://", "", n)
    n = re.split(r"[/?#]", n, maxsplit=1)[0]
    if n.startswith("www."):
        n = n[4:]
    if not n or n in SELF_HOSTS or n.endswith("." + DOMAIN) or IPLIKE.match(n):
        return ""
    return n


def rank(counts, top=TOP):
    return [{"name": k, "visits": v} for k, v in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))[:top] if v > 0]


def stats_rows(data):
    items = data.get("stats", data.get("data", [])) if isinstance(data, dict) else data
    return [it for it in items or [] if isinstance(it, dict)]


# ---- visitors (GoatCounter) ------------------------------------------------------------------------------------------

def visitors(gc, start, end):
    q = dict(start=f"{start}T00:00:00Z", end=f"{end}T23:59:59Z", limit=100)
    countries = {}
    for it in stats_rows(gc.get("stats/locations", **q)):
        name = str(it.get("name") or "").strip()
        if name and not name.startswith("("):
            countries[name] = countries.get(name, 0) + int(it.get("count") or 0)
    refs, direct = {}, 0
    for it in stats_rows(gc.get("stats/toprefs", **q)):
        count = int(it.get("count") or 0)
        name = str(it.get("name") or "")
        if not name:
            direct += count
            continue
        dom = referrer_domain(name) if "." in name else (name.strip() if PLAIN.match(name.strip()) else "")
        if dom:  # search engines come as a name (Google), pages of our own site are dropped
            refs[dom] = refs.get(dom, 0) + count
    camps = {}
    for it in stats_rows(gc.get("stats/campaigns", **q)):
        name = str(it.get("name") or "").strip().lower()
        if SLUG.match(name) and not name.isdigit():
            camps[name] = camps.get(name, 0) + int(it.get("count") or 0)
    return {"countries": rank(countries), "referrers": rank(refs), "campaigns": rank(camps), "direct": direct}


def download_clicks(gc, start, end):
    """{platform: clicks} for the 'download: <file>' events (the v0 hits endpoint has no path filter: page all paths)."""
    out, exclude = {}, []
    for _ in range(50):  # pages of 100 paths
        q = dict(start=f"{start}T00:00:00Z", end=f"{end}T23:59:59Z", limit=100)
        if exclude:
            q["exclude_paths"] = ",".join(map(str, exclude))
        data = gc.get("stats/hits", **q)
        hits = data.get("hits", [])
        for h in hits:
            path = str(h.get("path", ""))
            if path.startswith("download: "):
                p = platform_of(re.sub(r" \[[^\]]*\]$", "", path[len("download: "):]))
                out[p] = out.get(p, 0) + int(h.get("count") or 0)
        exclude += [h["path_id"] for h in hits if "path_id" in h]
        if not hits or not data.get("more"):
            break
    return [{"name": k, "clicks": v} for k, v in sorted(out.items(), key=lambda kv: (-kv[1], kv[0])) if v > 0]


def collect_visitors(gc, today):
    d30 = (today - timedelta(days=29)).isoformat()
    res = {"since_30d": d30, "since_all": SINCE}
    for name, start in (("d30", d30), ("all", SINCE)):
        res[name] = visitors(gc, start, today.isoformat())
        res[name]["download_clicks"] = download_clicks(gc, start, today.isoformat())
    return res


# ---- installs (Cloudflare) -------------------------------------------------------------------------------------------

QUERY = """query($zone: String!, $from: Time!, $to: Time!) { viewer { zones(filter: {zoneTag: $zone}) {
  httpRequestsAdaptiveGroups(limit: 400, orderBy: [count_DESC],
    filter: {datetime_geq: $from, datetime_lt: $to, clientRequestPath: "/latest.json"%s}) {
    count dimensions { clientCountryName } } } } }"""
UA_FILTER = ', userAgent_like: "SculptForge%"'


class Cloudflare:
    def __init__(self, token):
        self.token = token

    def call(self, url, body=None):
        req = urllib.request.Request(url, data=json.dumps(body).encode() if body else None,
                                     headers={"Authorization": f"Bearer {self.token}", "Content-Type": "application/json"})
        return http_json(req)

    def zone(self):
        res = self.call(f"{CF_ZONES}?name={DOMAIN}")
        zones = res.get("result") or []
        return zones[0]["id"] if zones else None

    def day(self, zone, start, end, ua):
        res = self.call(CF_GRAPHQL, {"query": QUERY % (UA_FILTER if ua else ""),
                                     "variables": {"zone": zone, "from": start, "to": end}})
        if res.get("errors"):
            raise ValueError(str(res["errors"][0].get("message", "error"))[:200])
        zones = (res.get("data") or {}).get("viewer", {}).get("zones") or []
        return (zones[0]["httpRequestsAdaptiveGroups"] if zones else [])


def collect_installs(cf, zone, now):
    """Update checks by country over INSTALL_DAYS (one 24 h query per day: the free plan's adaptive window)."""
    totals, ua = {}, True
    for i in range(INSTALL_DAYS, 0, -1):
        end = now - timedelta(days=i - 1)
        window = (end - timedelta(days=1)).strftime("%Y-%m-%dT%H:%M:%SZ"), end.strftime("%Y-%m-%dT%H:%M:%SZ")
        try:
            rows = cf.day(zone, *window, ua)
        except ValueError:
            if not ua:
                raise
            ua = False  # the filter on the app's user agent isn't accepted: count every client of /latest.json
            rows = cf.day(zone, *window, ua)
        for r in rows:
            code = (r.get("dimensions") or {}).get("clientCountryName") or ""
            if re.match(r"^[A-Z]{2}$", code):
                totals[code] = totals.get(code, 0) + int(r.get("count") or 0)
    checks = sum(totals.values())
    return {"days": INSTALL_DAYS, "checks": checks, "per_day": round(checks / INSTALL_DAYS),
            "app_clients_only": ua,
            "countries": [{"code": k, "checks": v} for k, v in sorted(totals.items(), key=lambda kv: (-kv[1], kv[0])) if v > 0][:TOP],
            "version": None}


# ---- main ------------------------------------------------------------------------------------------------------------

def read(path):
    try:
        return open(os.path.expanduser(path)).read().strip()
    except OSError:
        return ""


def build(sf, now):
    out = {"note": "Aggregate counts only: by country, referrer domain, campaign tag and platform. No IPs, no per-person data."}
    key = read(f"{sf}/secrets/goatcounter.key")
    if key:
        out["visitors"] = collect_visitors(GoatCounter(key), now.date())
    token = read(f"{sf}/secrets/cf-analytics.token")
    if token:
        cf = Cloudflare(token)
        zone = read(f"{sf}/secrets/cf-analytics.zone") or cf.zone()
        if not zone:
            raise SystemExit(f"Cloudflare: no zone id for {DOMAIN}: put it in {sf}/secrets/cf-analytics.zone")
        out["installs"] = collect_installs(cf, zone, now)
    return out


def write(path, data, now):
    old = {}
    try:
        old = json.load(open(path))
    except (OSError, ValueError):
        pass
    if {k: v for k, v in old.items() if k != "updated"} == data:
        return False
    data = {"updated": now.strftime("%Y-%m-%dT%H:%M:%SZ"), **data}
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        json.dump(data, f, indent=1, ensure_ascii=False)
        f.write("\n")
    os.replace(tmp, path)
    return True


def self_test():
    assert platform_of("SculptForge-windows-x86_64-setup.exe") == "Windows"
    assert platform_of("v0.15.3/SculptForge-0.15.3-darwin-universal.dmg") == "macOS"
    assert platform_of("sculptforge_amd64.deb") == "Linux"
    assert platform_of("sculptforge_bridge.zip") == "Bridge plug-in"
    assert platform_of("releases page") == "Releases page"
    assert referrer_domain("https://www.YouTube.com/watch?v=x") == "youtube.com"
    assert referrer_domain("sculptforge.app/guide/whats-new.html") == ""
    assert referrer_domain("192.168.1.4") == ""
    assert referrer_domain("m.facebook.com/l.php?u=1") == "m.facebook.com"

    class FakeGC:
        def get(self, path, **q):
            if path == "stats/locations":
                return {"stats": [{"name": "Japan", "count": 5}, {"name": "(unknown)", "count": 9}, {"name": "Canada", "count": 7}]}
            if path == "stats/toprefs":
                return {"stats": [{"name": "Google", "count": 8, "ref_scheme": "g"}, {"name": "", "count": 4, "ref_scheme": "o"},
                                  {"name": "sculptforge.app/x", "count": 3, "ref_scheme": "h"},
                                  {"name": "www.youtube.com", "count": 2, "ref_scheme": "h"},
                                  {"name": "youtube.com/watch?v=1", "count": 1, "ref_scheme": "h"}]}
            if path == "stats/campaigns":
                return {"stats": [{"name": "ig-boost", "count": 6}, {"name": "Someone's Name!", "count": 9}]}
            if "exclude_paths" in q:
                return {"hits": [], "more": False}
            return {"hits": [{"path": "download: SculptForge-macos.dmg", "count": 3, "path_id": 1},
                             {"path": "download: v0.1/a-windows.exe [site]", "count": 4, "path_id": 2},
                             {"path": "checkout: member", "count": 99, "path_id": 3}], "more": True}
    v = visitors(FakeGC(), "2026-01-01", "2026-01-31")
    assert v["countries"] == [{"name": "Canada", "visits": 7}, {"name": "Japan", "visits": 5}], v
    assert v["referrers"] == [{"name": "Google", "visits": 8}, {"name": "youtube.com", "visits": 3}], v
    assert v["campaigns"] == [{"name": "ig-boost", "visits": 6}] and v["direct"] == 4, v
    assert download_clicks(FakeGC(), "2026-01-01", "2026-01-31") == [{"name": "Windows", "clicks": 4}, {"name": "macOS", "clicks": 3}]

    class FakeCF:
        def __init__(self, reject_ua=False):
            self.reject_ua, self.n = reject_ua, 0

        def day(self, zone, start, end, ua):
            self.n += 1
            if ua and self.reject_ua:
                raise ValueError("unknown field")
            return [{"count": 10, "dimensions": {"clientCountryName": "US"}}, {"count": 4, "dimensions": {"clientCountryName": "XX1"}},
                    {"count": 2, "dimensions": {"clientCountryName": "CA"}}]
    i = collect_installs(FakeCF(), "z", datetime(2026, 12, 8, tzinfo=timezone.utc))
    assert i["checks"] == 84 and i["per_day"] == 12 and i["app_clients_only"] and i["version"] is None, i
    i = collect_installs(FakeCF(True), "z", datetime(2026, 12, 8, tzinfo=timezone.utc))
    assert i["checks"] == 84 and not i["app_clients_only"], i
    print("self-test ok")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default="website/stats/where.json")
    ap.add_argument("--sf", default="~/Work/.sf", help="folder with secrets/goatcounter.key and secrets/cf-analytics.token")
    ap.add_argument("--dry-run", action="store_true", help="print the JSON, write nothing")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args(argv)
    if a.self_test:
        return self_test()
    now = datetime.now(timezone.utc)
    data = build(os.path.expanduser(a.sf), now)
    if a.dry_run:
        print(json.dumps(data, indent=1, ensure_ascii=False))
        return
    if len(data) == 1:  # only the note: no key, no token
        print("unchanged (no GoatCounter key, no Cloudflare token)")
        return
    print("updated" if write(a.out, data, now) else "unchanged")


if __name__ == "__main__":
    main(sys.argv[1:])
