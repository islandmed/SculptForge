---
changed: Repo tooling only: the iPad TestFlight step no longer fails when Apple adds a build to the Core team group by itself. No app change.
---
Reviewers: scripts/ios-testflight-group.py add_build treats HTTP 422 "Builds cannot be assigned to this internal group" like 409 (the group has access to all builds) after re-listing the group's builds until the build shows up (up to 2 minutes, else exit 7); any other 422 still fails. AscError keeps the error detail for the match (never printed). Tests in tests/ios_testflight_group_test.py (422 with and without the text, never listed, 409 unchanged).
