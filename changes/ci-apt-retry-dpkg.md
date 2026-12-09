---
whats_new: Repo tooling only.
---
Repo tooling only: packaging/linux/apt-retry.sh no longer kills apt-get mid-dpkg (only the download phase is time-limited, a broken dpkg is repaired before each retry).
