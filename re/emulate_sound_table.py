#!/usr/bin/env python3
"""Recover the sound-id → WAV path table by emulating the game's own lookup (FUN_00485f70).

    python3 re/emulate_sound_table.py "Pax Imperia.exe" > sounds.tsv     (needs pefile, unicorn)

FUN_00485f70(int id, char *out) is a large hand-written switch that copies a path string into `out`.
We map the PE into Unicorn, call it for every id in 0..65535 and record what it wrote.
"""
import struct, sys
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UcError
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EIP

FUNC = 0x485f70
pe = pefile.PE(sys.argv[1])
base = pe.OPTIONAL_HEADER.ImageBase
size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
mu = Uc(UC_ARCH_X86, UC_MODE_32)
mu.mem_map(base, size)
mu.mem_write(base, pe.get_memory_mapped_image())
STACK, BUF, RET = 0x100000, 0x200000, 0x300000
mu.mem_map(STACK, 0x10000); mu.mem_map(BUF, 0x1000); mu.mem_map(RET, 0x1000)
mu.mem_write(RET, b'\xf4')  # hlt

for sid in range(0, 65536):
    mu.mem_write(BUF, b'\0' * 260)
    sp = STACK + 0x8000
    mu.mem_write(sp, struct.pack('<III', RET, sid, BUF))
    mu.reg_write(UC_X86_REG_ESP, sp)
    try:
        mu.emu_start(FUNC, RET, count=100000)
    except UcError as e:
        print(f'# {sid}: {e}', file=sys.stderr)
        continue
    path = bytes(mu.mem_read(BUF, 260)).split(b'\0')[0]
    if path:
        print(f'{sid}\t{path.decode("latin1")}')
