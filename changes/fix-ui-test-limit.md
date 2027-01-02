---
fixed: An interface test that is cut off at its frame limit now fails and names the line it had reached. It used to pass. The tests only, not the app.
---
Found on ui_monkey_many, which had tried 73 of its 200 seeds and said PASS. It now runs in four parts of 50 seeds. Seven opt-in benches that measure
nothing without their switch now say Skipped instead of Passed.
