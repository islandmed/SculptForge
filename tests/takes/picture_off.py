#!/usr/bin/env python3
# The takes that compare the picture as the pen left it with the mesh's own frame of the same stroke (SF_PICTURE_SHOTS).
import struct, zlib


def png(path):  # 8 bits a channel, RGB or RGBA: (width, height, channels, rows)
    data = open(path, "rb").read()
    w, h, bits, kind = struct.unpack(">IIBB", data[16:26])
    assert data[:8] == b"\x89PNG\r\n\x1a\n" and bits == 8 and kind in (2, 6), path
    n, at, packed = (3 if kind == 2 else 4), 8, b""
    while at < len(data):
        size, = struct.unpack(">I", data[at:at + 4])
        if data[at + 4:at + 8] == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += size + 12
    raw, rows, last, step = zlib.decompress(packed), [], bytearray(w * n), w * n + 1
    for y in range(h):
        f, row = raw[y * step], bytearray(raw[y * step + 1:(y + 1) * step])
        for i in range(len(row) if f else 0):
            a, b, c = row[i - n] if i >= n else 0, last[i], last[i - n] if i >= n else 0
            if f == 4:
                p = a + b - c
                da, db, dc = abs(p - a), abs(p - b), abs(p - c)
                guess = a if da <= db and da <= dc else b if db <= dc else c
            else:
                guess = (0, a, b, (a + b) // 2)[f]
            row[i] = (row[i] + guess) & 255
        rows.append(row)
        last = row
    return w, h, n, rows


def off(prefix):  # (the share of the change that is wrong, how many pixels changed, the change's mean)
    before, picture, mesh = (png(prefix + s) for s in ("-before.png", "-picture.png", "-mesh.png"))
    assert before[:3] == picture[:3] == mesh[:3], "the three frames differ in size"
    w, h, n, _ = mesh
    wrong = change = pixels = 0
    for y in range(h):
        a, b, c = before[3][y], picture[3][y], mesh[3][y]
        if a == c and a == b:
            continue
        for x in range(w):
            i = x * n
            d = [abs(c[i + k] - a[i + k]) for k in range(3)]
            e = [abs(b[i + k] - c[i + k]) for k in range(3)]
            if max(d) > 6 or max(e) > 6:  # (what the picture alone changed counts too)
                pixels += 1
                change += sum(d)
                wrong += sum(e)
    return wrong / max(change, 1), pixels, change / max(3 * pixels, 1)
