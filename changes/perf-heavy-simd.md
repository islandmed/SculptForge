---
changed: Big brushes on heavy models: Standard and Clay work out four vertices at once, and the sculpt comes out exactly as
  before, bit for bit. Measured on a 28M-triangle model with a brush reaching 3.4M vertices, 4 threads: that part of a dab
  takes 16 ms instead of 42. PC builds only for now (Windows, Linux and Intel Macs); Apple silicon and other ARM machines keep
  the old loop until their builds show the same bits.
---
