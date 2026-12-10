---
changed: **Command line**: `sculptforge --portable-selftest` also writes its report to the file named by the `SF_SELFTEST_OUT` environment variable, for scripts that cannot read the Windows program's output (it has no console).
no test: tests/portable_data.cmake runs this and reads the report file
---
Test-only in effect (retro 104): the Windows Packages portable_data step 3 saw empty stdout now and then; the test now checks the report file.
Nothing for users to try. Cause not reproduced (4,200 runs on sfwin): see REPORT.md.
