---
changed: Repo tooling and the unlisted maintainer stats page only: the hourly download-stats run also keeps SourceForge's daily downloads, countries and operating systems, and the stats page shows them next to the GitHub numbers. No app change.
---
Reviewers: tools/download-stats.py writes sourceforge.json (project daily totals, UTC days, all-time and last-30-days by country and operating system) next to history.json; a SourceForge outage logs and keeps the old file, the run never fails on it. The workflow saves/restores the file on the download-stats branch. website/stats/index.html stacks SourceForge on the GitHub bars, adds per-source and combined all-time tiles, country (top 15) and operating-system tables, minor-release markers, and hides all of it if sourceforge.json is missing.
