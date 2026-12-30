---
fixed: Internal testing only, nothing changes in use: when the app hangs while it starts in a test, the log now names the step it hangs in.
no test: it has one, outside tests/: ctest test_warm_ui (tools/test/warm_ui.py self-test): a start that hangs names its step and is sampled; and the new ui_startup_steps: the real app names its steps in order
---
Tests only, nothing a user sees. On macOS a UI test's app stood still for 258 s before its first log line, and nothing said where (ui_save_waits_export,
timed out after 290 s, passed the second time in 23 s). With SF_STARTUP_TIMES=1 the app now names each start-up step when it reaches it, flushed at once
(src/app/StartupTimes.h), where it used to print the time of a step that was over. On macOS and Linux the UI tests that start an app
of their own set it; on Windows only ui_startup_steps does, the other tests there name no steps. On macOS
an app that prints nothing for 60 s is sampled: every thread's stack goes into build/ui-stalls, uploaded beside the job's second tries. No limit is longer.
