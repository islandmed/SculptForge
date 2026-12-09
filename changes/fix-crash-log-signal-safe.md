---
no test: the crash handler path is covered by the crash_log and crash_summary tests (a forced crash writes the note); this only moves one sysconf call out of the handler and takes a lock
---
Follow-up from the cto's review of feat/crash-recovery-design: the page size is read once in start() (sysconf is not async-signal-safe), and the previous log is read and parsed once under its lock.
