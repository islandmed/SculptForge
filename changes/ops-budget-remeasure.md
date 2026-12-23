---
changed: Tests: a test over its time budget in a busy parallel run is always measured again alone before it counts, however many there are;
  three that are over alone too end the run as a real slowdown.
---
Tests only, nothing in the app changes. More than 8 over budget used to fail unmeasured: 12 runs on the test PC in one day.
