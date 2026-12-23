---
changed: Big brushes on heavy models: Standard and Clay work out four vertices at once, and the sculpt comes out exactly as
  before, bit for bit. In our bench (PC, 4 threads, a 28M-triangle model, a brush reaching 3.4M vertices, normals carried
  through the dab as the app does from 6 threads and 160 px up) that part of a dab takes 17 ms instead of 49 to 65. PC builds
  only for now (Windows, Linux and Intel Macs); Apple silicon and other ARM machines keep the old loop until their builds
  show the same bits.
---
