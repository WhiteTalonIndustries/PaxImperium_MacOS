#!/usr/bin/env python3
"""Run the original galaxy-preview generator (FUN_00489eb0) in Unicorn and compare it with the port.

    python3 re/verify_preview.py "Pax Imperia.exe" "<port binary>" [seeds...]     (needs pefile, unicorn)
FUN_00489eb0(this): seeds the RNG with this+0x3e4, places 100 stars at this+0x5c (x,y pairs), reseeds
and writes 100 types (bytes) at this+0x37c. It only calls the RNG and pure rectangle helpers.
"""
import struct, subprocess, sys
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_ECX

exe, port = sys.argv[1], sys.argv[2]
seeds = [int(s) for s in sys.argv[3:]] or [0, 1, 42, 1234, 9999, 24999]
pe = pefile.PE(exe); base = pe.OPTIONAL_HEADER.ImageBase
size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
ok = True
for seed in seeds:
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(base, size); mu.mem_write(base, pe.get_memory_mapped_image())
    OBJ, STACK, RET = 0x100000, 0x200000, 0x300000
    mu.mem_map(OBJ, 0x1000); mu.mem_map(STACK, 0x10000); mu.mem_map(RET, 0x1000); mu.mem_write(RET, b'\xf4')
    mu.mem_write(OBJ + 0x3e4, struct.pack('<I', seed))
    sp = STACK + 0x8000; mu.mem_write(sp, struct.pack('<I', RET))
    mu.reg_write(UC_X86_REG_ESP, sp); mu.reg_write(UC_X86_REG_ECX, OBJ)
    mu.emu_start(0x489eb0, RET, count=50_000_000)
    orig = []
    for i in range(100):
        x, y = struct.unpack('<ii', bytes(mu.mem_read(OBJ + 0x5c + 8 * i, 8)))
        t = mu.mem_read(OBJ + 0x37c + i, 1)[0]
        orig.append((x, y, t))
    out = subprocess.run([port, '--preview-dump', str(seed)], capture_output=True, text=True).stdout.split('\n')
    mine = [tuple(map(int, l.split())) for l in out if l.strip()]
    same = sum(a == b for a, b in zip(orig, mine))
    print(f'seed {seed:5d}: {same}/100 stars identical')
    ok &= same == 100
sys.exit(0 if ok else 1)
