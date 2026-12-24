---
tour: none (test runner only)
---
no test: the change is in the UI test runner itself; every .sfui script with an env step runs it.
A store-build T0 segfaulted in getenv on a thumbnail thread while a script's env step set a variable.
