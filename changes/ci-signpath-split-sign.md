---
changed: **Build tooling**: Windows code signing is now a separate step after a release is published, so a release never waits for the signing approval. The Windows installer, portable zip and Claude Desktop bundle are published unsigned as before, and the signed versions replace them (with their checksums and checksum signature) once signing is approved; if it is denied or times out, the unsigned files simply stay.
---
Tooling only; nothing changes in the app. Design and every consumer of the Windows hashes: docs/releasing.md "Windows code signing". Lands only after SignPath Foundation issues the production certificate.
