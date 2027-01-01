---
fixed: Closing SculptForge can no longer hang when something is written to its log at that very moment.
---
- app/CrashLog.cpp: start() and stop() change SDL's log function without holding the crash log's own lock, which SDL's callback takes too.
- app/ScreenFirst.cpp: the mirrored points' list gives its time right when it is done after the app has closed.
