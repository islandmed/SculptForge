---
changed: Repo tooling only: the CI apt fallback now switches the runner images' mirror list (deb822 mirror+file sources), cuts each attempt to 4 minutes and shows the failed apt output. No app change.
---
Reviewers: packaging/linux/apt-retry.sh rewrites `mirror+file:` URIs as well as archive/mirrors.ubuntu.com ones, so the second and third mirror really change something; APT_RETRY_TIMEOUT defaults to 240 s (was 900); a failed attempt's last 40 lines go to stderr and $GITHUB_STEP_SUMMARY. tests/apt_retry_test.sh (ctest apt_retry, already in T0) gets a deb822 + mirror+file fixture and the stderr/summary asserts. android.yml and play.yml install through apt-retry.sh instead of a raw loop.
