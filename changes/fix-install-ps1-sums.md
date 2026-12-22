---
fixed: The Windows install command (`irm .../install.ps1 | iex`) works in Windows PowerShell again: it stopped with "is not in
  SHA256SUMS.txt" because it read the checksum file as bytes. Every download is still checked before it is installed.
---
GitHub serves SHA256SUMS.txt as application/octet-stream, so Invoke-WebRequest's .Content is a byte array in Windows PowerShell 5.1.
