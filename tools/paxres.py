#!/usr/bin/env python3
"""Pax Imperia: Eminent Domain resource tools (reverse-engineered).

Container format ("II" resource file, little-endian port of a Mac resource fork):
    char[2]  "II"
    u32      type_count
    repeat type_count:
        char[4] tag (stored byte-reversed, e.g. b"CIPP" == 'PPIC')
        u32     entry_count
        repeat entry_count: u32 id, u32 offset (absolute)
    resource payloads; size = next offset - offset

PPIC (8-bit image), see FUN_004438c0 in the exe:
    u32 palette_id, i32 origin_x, i32 origin_y, u32 width, u32 height,
    u32 data_size, u32 reserved
    u32 row_offset[height-1]      # rows 1..h-1; row 0 starts at 0
    u8  data[data_size]           # RLE: b<0xC0 -> 1 px of b; else (b-0xC0) px of next byte
    Palette index 1 = transparent.

CPLT (palette): u32 id, 256 * (u8 r, g, b)

Usage:
    paxres.py list FILE
    paxres.py export FILE OUTDIR [--pal PalData] [--ids 1,2,3]
"""
import os, struct, sys, zlib


def tag_of(raw):
    return raw[::-1].decode('latin1')


def read_resfile(path):
    d = open(path, 'rb').read()
    if d[:2] != b'II':
        raise ValueError(f'{path}: not an II resource file')
    ntypes, = struct.unpack_from('<I', d, 2)
    o = 6
    types = []
    for _ in range(ntypes):
        tag = tag_of(d[o:o + 4]); n, = struct.unpack_from('<I', d, o + 4); o += 8
        ents = [struct.unpack_from('<II', d, o + 8 * i) for i in range(n)]; o += 8 * n
        types.append((tag, ents))
    offs = sorted({off for _, es in types for _, off in es}) + [len(d)]
    nxt = {a: b for a, b in zip(offs, offs[1:])}
    res = {}
    for tag, es in types:
        res[tag] = {rid: d[off:nxt[off]] for rid, off in es}
    return res


def load_palettes(path):
    res = read_resfile(path)['CPLT']
    return {rid: [tuple(p[4 + 3 * i:7 + 3 * i]) for i in range(256)] for rid, p in res.items()}


def decode_ppic(p):
    pal, ox, oy, w, h, size, _ = struct.unpack_from('<IiiIIII', p, 0)
    rows = [0] + list(struct.unpack_from(f'<{h - 1}I', p, 28)) if h else []
    data = p[28 + 4 * max(h - 1, 0):]
    pix = bytearray(w * h)
    for y, ro in enumerate(rows):
        i, x, base = ro, 0, y * w
        while x < w:
            b = data[i]; i += 1
            if b >= 0xC0:
                n = b - 0xC0; b = data[i]; i += 1
            else:
                n = 1
            n = min(n, w - x)
            pix[base + x:base + x + n] = bytes([b]) * n
            x += n
    return dict(pal=pal, ox=ox, oy=oy, w=w, h=h, pixels=bytes(pix))


def write_png(path, w, h, pixels, palette, transparent=1):
    def chunk(t, b):
        return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
    raw = b''.join(b'\0' + pixels[y * w:(y + 1) * w] for y in range(h))
    plte = b''.join(bytes(c) for c in palette)
    trns = bytes(255 if i != transparent else 0 for i in range(256))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)))
        f.write(chunk(b'PLTE', plte))
        f.write(chunk(b'tRNS', trns))
        f.write(chunk(b'IDAT', zlib.compress(raw, 6)))
        f.write(chunk(b'IEND', b''))


def main(argv):
    if len(argv) < 3:
        print(__doc__); return 1
    cmd, path = argv[1], argv[2]
    res = read_resfile(path)
    if cmd == 'list':
        for tag, ents in res.items():
            print(tag, len(ents))
            for rid, p in list(ents.items()):
                extra = ''
                if tag == 'PPIC':
                    pal, ox, oy, w, h = struct.unpack_from('<IiiII', p)
                    extra = f'{w}x{h} pal={pal}'
                print(f'  {rid:7d} {len(p):8d} {extra}')
    elif cmd == 'export':
        out = argv[3]; os.makedirs(out, exist_ok=True)
        palpath = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(path))), 'Data', 'PalData')
        ids = None
        for i, a in enumerate(argv):
            if a == '--pal': palpath = argv[i + 1]
            if a == '--ids': ids = {int(x) for x in argv[i + 1].split(',')}
        pals = load_palettes(palpath)
        n = 0
        for rid, p in res.get('PPIC', {}).items():
            if ids and rid not in ids: continue
            img = decode_ppic(p)
            if img['w'] == 0 or img['h'] == 0: continue
            write_png(os.path.join(out, f'{rid}.png'), img['w'], img['h'], img['pixels'],
                      pals.get(img['pal'], pals[min(pals)]))
            n += 1
        print(f'exported {n} images to {out}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
