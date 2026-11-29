---
---
Tests only (Windows/macOS CI runners): the stb patch test reads CRLF checkouts; the HTTP stop-cap test waits for its quick worker to run before timing; the quit-during-request test uses the window driver on Windows (offscreen needs EGL); the cloth panel test waits up to 30 s for idle. No app change.
