---
whats_new: Repo tooling only.
tour: none (CI only)
---
Repo tooling only: packaging/linux/apt-retry.sh waits and retries on the same mirror when apt gets a 404 for package files (a mirror mid-sync; up to 3 waits of APT_RETRY_404_WAIT, default 300 s), and the repair's `apt-get -f install -y` now runs under the install timeout.
