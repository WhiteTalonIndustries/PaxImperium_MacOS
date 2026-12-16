#!/usr/bin/env python3
"""Dump every decodable asset of an imported game to browsable files.

    python3 tools/dump_all.py <game dir> <out dir>      (needs numpy)

<game dir> is the imported `game/` folder (Image/, Data/). Output:
    images/<Archive>/<id>.png   PPIC images; palette auto-picked (see palette_guess.csv)
    strings/STR#_<id>.txt        string lists, one string per line, "index: text"
    views/VIEW_<id>.json         VIEW layouts: header + raw children (button records decoded)
    fonts/pftN_face{0,1}.png     glyph sheets
    data/<Type>_<id>.bin         every other resource, raw
Images are written with an index; all of this is derived from copyrighted data: keep it private.
"""
import json, os, struct, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paxres  # noqa: E402


def best_palette(pixels, w, h, pal_arrays):
    a = np.frombuffer(pixels, np.uint8).reshape(h, w)
    l, r = a[:, :-1].ravel(), a[:, 1:].ravel()
    m = (l != 1) & (r != 1)
    l, r = l[m], r[m]
    if l.size > 40000:
        idx = np.random.default_rng(0).choice(l.size, 40000, replace=False)
        l, r = l[idx], r[idx]
    if l.size == 0:
        return 1003, 0.0
    scores = {pid: float(np.abs(p[l] - p[r]).sum(1).mean()) for pid, p in pal_arrays.items()}
    pid = min(scores, key=scores.get)
    return pid, scores[pid]


def dump_images(game, out, pals):
    pal_arrays = {k: np.array(v, np.int32) for k, v in pals.items()}
    guess = open(os.path.join(out, 'palette_guess.csv'), 'w')
    guess.write('archive,id,width,height,palette,roughness\n')
    for name in sorted(os.listdir(os.path.join(game, 'Image'))):
        if not name.lower().endswith('.img'):
            continue
        arch = name[:-4]
        d = os.path.join(out, 'images', arch)
        os.makedirs(d, exist_ok=True)
        res = paxres.read_resfile(os.path.join(game, 'Image', name)).get('PPIC', {})
        for rid, p in res.items():
            img = paxres.decode_ppic(p)
            if not img['w'] or not img['h']:
                continue
            pid, score = best_palette(img['pixels'], img['w'], img['h'], pal_arrays)
            paxres.write_png(os.path.join(d, f'{rid}.png'), img['w'], img['h'], img['pixels'], pals[pid])
            guess.write(f"{arch},{rid},{img['w']},{img['h']},{pid},{score:.1f}\n")
        print(f'  {arch}: {len(res)} images', flush=True)


def dump_strings(game, out):
    d = os.path.join(out, 'strings'); os.makedirs(d, exist_ok=True)
    res = paxres.read_resfile(os.path.join(game, 'Data', 'StrData'))['STR#']
    for rid, r in res.items():
        count, = struct.unpack_from('<I', r, 4)
        o, lines = 12, []
        for i in range(count):
            n, = struct.unpack_from('<H', r, o); o += 2
            lines.append(f'{i}: ' + r[o:o + n].decode('mac_roman').replace('\r', '\\r').replace('\n', '\\n'))
            o += n
        open(os.path.join(d, f'STR#_{rid}.txt'), 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
    print(f'  strings: {len(res)} lists')


def dump_views(game, out):
    d = os.path.join(out, 'views'); os.makedirs(d, exist_ok=True)
    res = paxres.read_resfile(os.path.join(game, 'Data', 'ViewData'))['VIEW']
    for rid, r in res.items():
        cls, vid, x, y, w, h, a, b = struct.unpack_from('<8i', r, 0)
        n, = struct.unpack_from('<H', r, 32)
        view = dict(id=vid, background_image=vid, rect=[x, y, w, h], flags=[a, b], child_count=n, children=[])
        o = 34
        while o + 32 <= len(r):
            c = struct.unpack_from('<8i', r, o)
            child = dict(cls=c[0], id=c[1], rect=list(c[2:6]), visible=c[6], enabled=c[7], offset=o)
            if c[0] == 8002 and o + 72 <= len(r):  # button, see docs/FORMATS.md
                img, sl, si = struct.unpack_from('<3i', r, o + 33)
                b7 = r[o + 45:o + 52]
                child.update(type='button', image=img, string=[sl, si], color=b7[0], hover_color=b7[1],
                             unknown=b7[2:4].hex(), align=b7[4], font=b7[5], unknown2=b7[6],
                             text_anchor=list(struct.unpack_from('<2i', r, o + 52)),
                             sound=struct.unpack_from('<i', r, o + 68)[0])
                o += 72
            else:
                child.update(type='unknown', raw=r[o:].hex())  # record size unknown: stop here
                view['children'].append(child)
                break
            view['children'].append(child)
        json.dump(view, open(os.path.join(d, f'VIEW_{rid}.json'), 'w'), indent=1)
    print(f'  views: {len(res)}')


def dump_fonts(game, out, pals):
    d = os.path.join(out, 'fonts'); os.makedirs(d, exist_ok=True)
    for n in (8, 9, 10, 11, 12, 14, 18):
        data = open(os.path.join(game, 'Data', f'pft{n}'), 'rb').read()
        first, last, h = struct.unpack_from('<HHI', data, 2)
        o, face = 10, 0
        while o + 4 <= len(data) and face < 2:
            o += 4
            glyphs = []
            if first != 0xFFFF:
                for c in range(first, last + 1):
                    w, = struct.unpack_from('<I', data, o); o += 4
                    if w:
                        sz, = struct.unpack_from('<I', data, o); o += 4
                        glyphs.append((c, w, sz // h, data[o:o + sz])); o += sz
            if glyphs:
                cell = max(g[2] for g in glyphs) * 8 + 2
                cols = 16; rows = (256 + cols - 1) // cols
                W, H = cols * cell, rows * (h + 2)
                px = bytearray(W * H)
                for c, w, rb, bits in glyphs:
                    ox, oy = (c % cols) * cell, (c // cols) * (h + 2)
                    for yy in range(h):
                        for xx in range(rb * 8):
                            if bits[yy * rb + (xx >> 3)] & (0x80 >> (xx & 7)):
                                px[(oy + yy) * W + ox + xx] = 255
                paxres.write_png(os.path.join(d, f'pft{n}_face{face}.png'), W, H, bytes(px), pals[1001], transparent=-1)
            face += 1
            if o + 8 > len(data):
                break
            first, last = struct.unpack_from('<HH', data, o); o += 4
    print('  fonts done')


def dump_raw(game, out):
    d = os.path.join(out, 'data'); os.makedirs(d, exist_ok=True)
    for name in os.listdir(os.path.join(game, 'Data')):
        if name.startswith('pft') or name in ('StrData', 'ViewData', 'PalData', 'PrefData'):
            continue
        try:
            res = paxres.read_resfile(os.path.join(game, 'Data', name))
        except Exception:
            continue
        for tag, ents in res.items():
            for rid, r in ents.items():
                open(os.path.join(d, f'{name}_{tag}_{rid}.bin'), 'wb').write(r)
    print('  raw data done')


def main():
    game, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    pals = paxres.load_palettes(os.path.join(game, 'Data', 'PalData'))
    dump_strings(game, out)
    dump_views(game, out)
    dump_fonts(game, out, pals)
    dump_raw(game, out)
    dump_images(game, out, pals)
    print('done')


if __name__ == '__main__':
    main()
