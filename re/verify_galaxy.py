#!/usr/bin/env python3
"""Run the original universe generator (FUN_00497e00) in Unicorn and compare it with the port.

    python3 re/verify_galaxy.py "Pax Imperia.exe" "<port binary>" [seed stars]...   (needs pefile, unicorn)

The generator is run on a zeroed universe object with these stand-ins for the Windows environment:
  FUN_004a5800 operator new → bump allocator,  FUN_004a57f0 delete → no-op,
  FUN_004453d0 (load picture, thiscall ret 8) → a fake 30×30 picture,  FUN_0048b930 (load STR# string) → no-op,
  fs:[0] (SEH chain) → a small TIB via a GDT entry.
Compared: star positions/types, planet slots and every RNG-derived planet field, orbit angle/speed,
and the gate graph. Names are not compared (string resources are stubbed).
"""
import math, re, struct, subprocess, sys
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.x86_const import *

exe, port = sys.argv[1], sys.argv[2]
args = [int(a) for a in sys.argv[3:] if not a.startswith('--')] or [42, 20, 1234, 50, 9999, 100, 7, 35]
cases = list(zip(args[::2], args[1::2]))

pe = pefile.PE(exe)
BASE = pe.OPTIONAL_HEADER.ImageBase
SIZE = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
HEAP, HEAP_SIZE = 0x10000000, 0x4000000
STACK, RET, GDT, TIB, PIC, SETTINGS, UNIV = 0x200000, 0x300000, 0x310000, 0x320000, 0x330000, 0x340000, 0x20000000


def run(seed, stars):
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(BASE, SIZE); mu.mem_write(BASE, pe.get_memory_mapped_image())
    for a, n in ((HEAP, HEAP_SIZE), (STACK, 0x100000), (RET, 0x1000), (GDT, 0x1000), (TIB, 0x1000),
                 (PIC, 0x1000), (SETTINGS, 0x1000), (UNIV, 0x20000)):
        mu.mem_map(a, n)
    mu.mem_write(RET, b'\xf4')
    # Imports → stubs; a few Win32 memory functions are emulated, anything else stops the run.
    STUBS = RET + 0x100
    names = {}
    k = 0
    for entry in pe.DIRECTORY_ENTRY_IMPORT:
        for imp in entry.imports:
            stub = STUBS + 8 * k; k += 1
            mu.mem_write(stub, b'\xc3')
            mu.mem_write(imp.address, struct.pack('<I', stub))
            names[stub] = (imp.name or b'#%d' % imp.ordinal).decode()
    sizes = {}
    # GDT entry 1 = data segment based at TIB, selector 0x0b for FS.
    def desc(base, limit, access=0xf2, flags=0xc):
        return struct.pack('<HHBBBB', limit & 0xffff, base & 0xffff, (base >> 16) & 0xff, access,
                           (flags << 4) | ((limit >> 16) & 0xf), (base >> 24) & 0xff)
    mu.mem_write(GDT, b'\0' * 8 + desc(TIB, 0xfff) + desc(0, 0xfffff, 0x92))
    mu.reg_write(UC_X86_REG_GDTR, (0, GDT, 0x18, 0))
    mu.reg_write(UC_X86_REG_FS, 0x0b)
    mu.reg_write(UC_X86_REG_SS, 0x10)  # flat 32-bit stack segment (GDT entry 2)
    mu.mem_write(TIB, struct.pack('<I', 0xffffffff))
    # Fake picture: rect fields at +0xc..+0x18 (left, top, right, bottom).
    mu.mem_write(PIC + 0xc, struct.pack('<4i', 0, 0, 30, 30))
    heap = [HEAP]

    def ret_value(uc, value, argbytes=0):
        esp = uc.reg_read(UC_X86_REG_ESP)
        ra = struct.unpack('<I', uc.mem_read(esp, 4))[0]
        uc.reg_write(UC_X86_REG_EAX, value)
        uc.reg_write(UC_X86_REG_ESP, esp + 4 + argbytes)
        uc.reg_write(UC_X86_REG_EIP, ra)

    def hook(uc, addr, size, _):
        if addr == 0x4a5800:  # operator new(size), cdecl
            n = struct.unpack('<I', uc.mem_read(uc.reg_read(UC_X86_REG_ESP) + 4, 4))[0]
            p = heap[0]; heap[0] += (n + 15) & ~15
            uc.mem_write(p, b'\0' * n)
            ret_value(uc, p)
        elif addr == 0x4a57f0:  # operator delete, cdecl
            ret_value(uc, 0)
        elif addr == 0x4453d0:  # picture loader: thiscall, 2 stack args (ret 8)
            ret_value(uc, PIC, 8)
        elif addr == 0x48b930:  # STR# string loader, cdecl
            ret_value(uc, 0)
    for a in (0x4a5800, 0x4a57f0, 0x4453d0, 0x48b930):
        mu.hook_add(UC_HOOK_CODE, hook, begin=a, end=a)

    def arg(uc, i): return struct.unpack('<I', uc.mem_read(uc.reg_read(UC_X86_REG_ESP) + 4 + 4 * i, 4))[0]
    def alloc(uc, n):
        p = heap[0]; heap[0] += (max(n, 1) + 15) & ~15
        uc.mem_write(p, b'\0' * max(n, 1)); sizes[p] = n
        return p
    def imp_hook(uc, addr, size, _):
        name = names.get(addr)
        if name == 'timeGetTime': ret_value(uc, 0)
        elif name == 'GlobalAlloc': ret_value(uc, alloc(uc, arg(uc, 1)), 8)
        elif name in ('GlobalLock',): ret_value(uc, arg(uc, 0), 4)
        elif name in ('GlobalUnlock', 'GlobalFree'): ret_value(uc, 0, 4)
        elif name == 'GlobalSize': ret_value(uc, sizes.get(arg(uc, 0), 0), 4)
        elif name == 'GlobalReAlloc':
            h, n = arg(uc, 0), arg(uc, 1)
            p = alloc(uc, n); old = sizes.get(h, 0)
            if old: uc.mem_write(p, bytes(uc.mem_read(h, min(old, n))))
            ret_value(uc, p, 12)
        else:
            print('  unhandled import', name, file=sys.stderr); uc.emu_stop()
    mu.hook_add(UC_HOOK_CODE, imp_hook, begin=STUBS, end=STUBS + 8 * k)
    rng_log = []
    def rng_hook(uc, addr, size, _):
        esp = uc.reg_read(UC_X86_REG_ESP)
        ra, n = struct.unpack('<II', uc.mem_read(esp, 8))
        rng_log.append((n, ra))
    mu.hook_add(UC_HOOK_CODE, rng_hook, begin=0x472f30, end=0x472f30)
    RNG_LOG.append(rng_log)

    trail = []
    def tr(uc, addr, size, _):
        trail.append(addr)
        if len(trail) > 40: trail.pop(0)
    if '--trace' in sys.argv: mu.hook_add(UC_HOOK_CODE, tr)
    def bad(uc, access, addr, size, value, _):
        if trail: print('  trail', ' '.join(f'{a:x}' for a in trail[-25:]), file=sys.stderr)
        print(f'  unmapped access {access} at {addr:#x} size {size} eip {uc.reg_read(UC_X86_REG_EIP):#x}', file=sys.stderr)
        return False
    mu.hook_add(UC_HOOK_MEM_UNMAPPED, bad)
    GAME = HEAP + HEAP_SIZE - 0x10000  # zeroed game object (0x9ca4 bytes) for DAT_004d97d8
    mu.mem_write(0x4d97d8, struct.pack('<I', GAME))
    mu.mem_write(SETTINGS, struct.pack('<8i', 0, seed, stars, 15, 1, 3, 0, 0))
    sp = STACK + 0x80000
    mu.mem_write(sp, struct.pack('<II', RET, SETTINGS))
    mu.reg_write(UC_X86_REG_ESP, sp); mu.reg_write(UC_X86_REG_ECX, UNIV)
    mu.emu_start(0x497e00, RET, count=200_000_000)

    u32 = lambda a: struct.unpack('<I', mu.mem_read(a, 4))[0]
    i32 = lambda a: struct.unpack('<i', mu.mem_read(a, 4))[0]
    f64 = lambda a: struct.unpack('<d', mu.mem_read(a, 8))[0]
    arr = u32(UNIV + 0x9c4c)
    out = []
    for i in range(stars):
        s = arr + i * 0x100
        planets = []
        p = u32(s + 0xa8)
        while p:
            planets.append((u32(p + 0x218) - 1, i32(p + 0x1f4), i32(p + 0x200), i32(p + 0x1f8), i32(p + 0x204),
                            i32(p + 0x1e8), round(f64(p + 0x208)), round(f64(p + 0x50), 3), round(f64(p + 0x58), 3)))
            p = u32(p + 0x214)
        gates = []
        g0, n = u32(s + 0xb0), i32(s + 0xb4)
        for k in range(n):
            link = u32(g0 + k * 0x90 + 0x88)
            dest = u32(link + 0x78) if link else 0
            gates.append((dest - arr) // 0x100 if dest else -1)
        out.append(((i32(s + 0x18), i32(s + 0x1c)), i32(s + 0x20 + 0x80), sorted(planets), gates))
    return out


def port_dump(seed, stars):
    txt = subprocess.run([port, '--galaxy', str(seed), str(stars)], capture_output=True, text=True).stdout
    out = []
    for line in txt.splitlines():
        m = re.match(r'star\s+\d+ .* type (\d) at \(\s*(\d+),\s*(\d+)\)  gates:(.*)', line)
        if m:
            gates = [int(g) for g in re.findall(r'->(-?\d+)', m.group(4))]
            out.append([(int(m.group(2)), int(m.group(3))), int(m.group(1)), [], gates])
            continue
        m = re.match(r'\s+.* slot (\d) r\s+\d+ temp\s+(-?\d+) class (\d) atm (\d) f204 (\d) moons (\d) val (\d+) img \d+ angle ([\d.]+) speed ([+-][\d.]+)', line)
        if m:
            g = list(map(int, m.groups()[:7])) + [float(m.group(8)), float(m.group(9))]
            out[-1][2].append((g[0], g[1], g[2], g[3], g[4], g[5], g[6], round(g[7], 3), round(g[8], 3)))
    return [(a, b, sorted(c), d) for a, b, c, d in out]


RNG_LOG = []
ok = True
for seed, stars in cases:
    orig, mine = run(seed, stars), port_dump(seed, stars)
    diffs = []
    for i, (o, m) in enumerate(zip(orig, mine)):
        if o[0] != m[0] or o[1] != m[1]: diffs.append(f'star {i} pos/type {o[:2]} vs {m[:2]}')
        # angle: original keeps the raw angle before normalisation each step; compare modulo 360
        op = [p[:7] + (round(p[7] % 360, 1), p[8]) for p in o[2]]
        mp = [p[:7] + (round(p[7] % 360, 1), p[8]) for p in m[2]]
        if op != mp: diffs.append(f'star {i} planets\n   orig {op}\n   port {mp}')
        if o[3] != m[3]: diffs.append(f'star {i} gates {o[3]} vs {m[3]}')
    print(f'seed {seed:5d} stars {stars:3d}: ' + ('identical' if not diffs and len(orig) == len(mine) else f'{len(diffs)} differences'))
    for d in diffs[:4]: print('   ', d)
    if '--rng' in sys.argv:
        log = RNG_LOG[-1]
        start = next(i for i, (n, _) in enumerate(log) if n == 102)
        while log[start][0] == 102: start += 1
        print('   rng after names:', ' '.join(f'{n}@{ra:x}' for n, ra in log[start:start + 40]))
    ok &= not diffs
sys.exit(0 if ok else 1)
