---
changed: The network-guard test runs without the area filter, so CI's selective test runs no longer report it as failed ("0 tests"). Test setup only; nothing changes in the app.
---
Why: T0 sets SF_TEST_AREA, which hid the ai-area case, so the PASS regex never printed.
