---
fixed: Android: your sculpt is saved the moment you switch away from the app and comes back as it was, even when Android closed the app meanwhile; coming back also checks your membership again.
---
AppLifecycle.cpp: SDL hands the background/foreground/low-memory events to event watchers only (SDL_SendAppEvent) and Android's pause then
blocks in the event pump, so neither the save nor storeForeground ever ran on Android. The watcher saves on SDL's main thread inside the
pause; the return waits for the loop. The background_saved marker (quiet restore, no crash card) now on Android as on the iPad. iPad's
own path unchanged (window visibility). UI tests' app_background/app_foreground make SDL's own calls. Stacked on fix/signin-return-hourly.
