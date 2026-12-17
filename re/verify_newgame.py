#!/usr/bin/env python3
"""Run the original new-game routine FUN_0043ebf0 (empires → universe → home systems) in Unicorn and
compare it with the port (Game::New, `--newgame`).

    .venv/bin/python re/verify_newgame.py "Pax Imperia.exe" "<port binary>" [--all-rng] [--universe-rng]

The game's own resource managers load Data/GameData, HullData, TechData and StrData through emulated
file calls (from ~/Library/Application Support/PaxImperium/game). Compared per case: the generator
state after the universe and at the end, the number of draws after the universe, every empire's
flag, fleet style, species climate, home star, home planet slot and the planet's new climate and
value.
"""
import struct, sys
from pax_emu import Emu

import os, re, subprocess
exe, port = sys.argv[1], sys.argv[2]
gamedata = os.path.expanduser('~/Library/Application Support/PaxImperium/game/Data/GameData')
CASES = [(42, 20, 3, 3, 0), (42, 20, 3, 1, 0), (42, 20, 3, 5, 1), (7, 50, 7, 2, 3), (1234, 100, 15, 4, 5),
         (9999, 35, 5, 3, 2), (24999, 100, 15, 1, 7), (3, 20, 15, 5, 6), (555, 64, 10, 2, 4)]


def read_races(path):
    d = open(path, 'rb').read()
    ntypes = struct.unpack_from('<I', d, 2)[0]
    o = 6
    entries = []
    for _ in range(ntypes):
        tag = d[o:o + 4][::-1]; n = struct.unpack_from('<I', d, o + 4)[0]; o += 8
        for _ in range(n):
            entries.append((tag, *struct.unpack_from('<II', d, o))); o += 8
    offs = sorted(e[2] for e in entries) + [len(d)]
    races = []
    for tag, rid, off in entries:
        if tag != b'RACE': continue
        p = off + 8  # u32 class 7105, u32 id
        ln = struct.unpack_from('<H', d, p)[0]; name = d[p + 2:p + 2 + ln].decode('mac_roman'); p += 2 + ln
        ln = struct.unpack_from('<H', d, p)[0]; p += 2 + ln
        portrait, temp, tol = struct.unpack_from('<III', d, p); p += 12
        atm, phys, cult = d[p:p + 4], d[p + 4:p + 9], d[p + 9:p + 16]; p += 16
        chars = struct.unpack_from('<5b', d, p); res = struct.unpack_from('<5b', d, p + 5)
        races.append(dict(id=rid, name=name, portrait=portrait, temp=temp, tol=tol, atm=atm, phys=phys,
                          cult=cult, chars=chars, res=res))
    return races


races = read_races(gamedata)


def run(seed, stars, opponents, difficulty, player_species):
    emu = Emu(exe, trace='--trace' in sys.argv)
    import os
    emu.set_game_dir(os.path.dirname(os.path.dirname(os.path.abspath(gamedata))))
    emu.call(0x40d540)  # register the stream classes (FUN_00472ff0 table)
    # The game's own resource managers (they open Data/*Data through the emulated file calls).
    for init in (0x43fec0, 0x444ba0, 0x4919e0, 0x48b230):
        emu.call(init, this=emu.alloc(0x40))
        if emu.unhandled: sys.exit(1)
    emu.call(0x4737e0)  # tech category start indices (DAT_004da510) and the cube table
    del emu.hooks[0x48b930]  # real STR# strings from here on
    STRING_CTOR, NEWGAME, DESC_CTOR = 0x48a540, 0x43ebf0, 0x440ac0


    def make_species(r):
        """A RACE resource object as FUN_00440010 returns it: the species struct sits at +0xc."""
        obj = emu.alloc(0x60); s = obj + 0xc
        emu.call(STRING_CTOR, this=s + 0x2c); emu.call(STRING_CTOR, this=s + 0x38)
        emu.write(s, bytes(r['atm']) + bytes(r['phys']) + bytes(r['cult']))
        emu.write(s + 0x10, struct.pack('<5b5b', *r['chars'], *r['res']))
        emu.write(s + 0x1c, struct.pack('<IIII', r['temp'], r['tol'], r['portrait'], r['id']))
        return obj


    species_objs = [make_species(r) for r in races]
    emu.on(0x440010, lambda e: e.ret(species_objs[e.arg(0)]))

    GAME = emu.alloc(0xa000)
    emu.w32(0x4d97d8, GAME)
    APP = emu.alloc(0x200)          # DAT_004d9b6c: +0x7c = local player index
    emu.w32(0x4d9b6c, APP)
    app = emu.alloc(0x400)              # DAT_004d6e98: the application/screen manager (zeroed)
    emu.w32(0x4d6e98, app)
    queue = emu.alloc(0x100)            # +0x74: the UI message queue (FUN_0044c7a0 appends to it)
    emu.w32(app + 0x74, queue)
    emu.w32(queue + 0x8c, emu.alloc(8))
    posted = []
    contacts = []  # FUN_004704f0: the human's first-contact handler (message + First Contact.smk)
    emu.on(0x4704f0, lambda e: (contacts.append(e.ecx()), e.ret(0, 0xc)))
    emu.on(0x44c7a0, lambda e: (posted.append((e.u32(e.arg(0)), e.u32(e.esp()))), e.ret(0, 4)))

    name = emu.alloc(0x10); emu.call(STRING_CTOR, this=name)
    flag, fleet = 0, 0
    desc = emu.alloc(0x58)
    emu.call(DESC_CTOR, (species_objs[player_species] + 0xc, name, flag, fleet), this=desc)

    SETTINGS = emu.alloc(0x100)
    emu.write(SETTINGS, struct.pack('<6i', 0, seed, stars, opponents, 1, difficulty))
    emu.w32(SETTINGS + 0x18, desc)

    homes = []
    emu.on(0x4983f0, lambda e: (homes.append((e.arg(0), e.arg(1))), None)[1])  # observe only
    marks = {}
    emu.on(0x497e00, lambda e: marks.setdefault('rng_at_universe', len(e.rng_log)))
    emu.on(0x4987c0, lambda e: (marks.setdefault('rng_at_homes', len(e.rng_log)), marks.setdefault('state_at_homes', e.u32(0x4da4f8))))
    emu.call(NEWGAME, (SETTINGS,), this=GAME)
    if emu.unhandled: sys.exit(1)

    UNIV = GAME + 0x1c
    arr = emu.u32(UNIV + 0x9c4c)
    nstars = emu.i32(UNIV + 4)
    planet_star = {}
    for i in range(nstars):
        p = emu.u32(arr + i * 0x100 + 0xa8)
        while p:
            planet_star[p] = i; p = emu.u32(p + 0x214)
    n_emp = emu.i32(GAME + 0x9c90)
    out = []
    for k in range(n_emp):
        e = emu.u32(emu.u32(GAME + 0x9c8c) + 4 * k)
        kind = emu.call(emu.u32(emu.u32(e) + 4), this=e)
        desc = emu.u32(SETTINGS + 0x18 + 4 * k)
        planet = next((b for a, b in homes if a == e), 0)
        out.append((k, 'human' if kind == 0x1bbf else 'ai', emu.i32(desc + 0xc), emu.i32(desc + 0x10),
                    emu.i32(e + 0x1d1 * 4), emu.i32(e + 0x1d2 * 4), planet_star.get(planet, -1),
                    emu.u32(planet + 0x218) - 1, emu.i32(planet + 0x1f4), emu.i32(planet + 0x1f8),
                    round(emu.f64(planet + 0x208), 3)))
    sel = emu.u32(UNIV + 0x9c54)
    log = emu.rng_log
    start = marks['rng_at_homes']
    summary = dict(universe_calls=start - marks['rng_at_universe'], state_at_homes=marks['state_at_homes'],
                   calls_after=len(log) - start, final_state=emu.u32(0x4da4f8),
                   selected=(sel - arr) // 0x100 if sel else -1, contacts=len(contacts))
    if posted: print('    messages posted (vtables):', ' '.join(f'{v:x} from {r:x}' for v, r in posted))
    if '--rng' in sys.argv:
        print('   ', ' '.join(f'{n}={r}@{ra:x}' for n, r, ra in log[start:]))
    return out, summary


def port_run(seed, stars, opponents, difficulty, species):
    txt = subprocess.run([port, '--newgame', *map(str, (seed, stars, opponents, difficulty, species))],
                         capture_output=True, text=True).stdout
    out, summary = [], {}
    for line in txt.splitlines():
        m = re.match(r'empire (\d+) (human|ai)\s+flag (\d+) fleet (\d+) temp (-?\d+) tol (\d+) home star (\d+) '
                     r'slot (\d) pt (-?\d+) atm (\d) val ([\d.]+)', line)
        if m:
            g = m.groups()
            out.append((int(g[0]), g[1], *map(int, g[2:10]), round(float(g[10]), 3)))
        m = re.match(r'rng universe (\d+) state at homes (\d+), calls after universe (\d+) final state (\d+)', line)
        if m:
            summary.update(universe_calls=int(m[1]), state_at_homes=int(m[2]), calls_after=int(m[3]), final_state=int(m[4]))
        m = re.match(r'selected star (-?\d+) planet -?\d+ contacts (\d+)', line)
        if m: summary.update(selected=int(m[1]), contacts=int(m[2]))
    return out, summary


nums = [int(a) for a in sys.argv[3:] if not a.startswith('--')]
if len(nums) == 5: CASES = [tuple(nums)]
ok = True
for case in CASES:
    (o, os_), (m, ms) = run(*case), port_run(*case)
    diffs = [f'{k}: {os_[k]} vs {ms.get(k)}' for k in os_ if os_[k] != ms.get(k)]
    for a, b in zip(o, m):
        # The human's flag/fleet come from the settings; the port's dump uses 0/0 like the harness.
        if a != b: diffs.append(f'empire {a[0]}\n      orig {a}\n      port {b}')
    if len(o) != len(m): diffs.append(f'{len(o)} empires vs {len(m)}')
    print(f'seed {case[0]:5d} stars {case[1]:3d} opponents {case[2]:2d} difficulty {case[3]} species {case[4]}: '
          + ('identical' if not diffs else f'{len(diffs)} differences'))
    for d in diffs[:6]: print('   ', d)
    ok &= not diffs
sys.exit(0 if ok else 1)
