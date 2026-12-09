---
whats_new: Repo tooling only.
tour: none (repo tooling, nothing in the app)
---
Repo tooling only: packaging/linux/apt-retry.sh no longer kills apt-get mid-dpkg (only the download phase is time-limited, a broken dpkg is repaired before each retry).
