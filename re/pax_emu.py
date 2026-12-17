"""Shared Unicorn harness for running original game code (see verify_galaxy.py for the first use).

    emu = Emu(exe_path)
    p = emu.alloc(n)                       # zeroed heap block
    emu.call(addr, args, this=None)        # cdecl/stdcall/thiscall: args pushed right-to-left, ECX = this
    emu.u32(a), emu.i32(a), emu.f64(a), emu.w32(a, v)

Stand-ins for the Windows environment: operator new (FUN_004a5800) → bump allocator, delete → no-op,
picture loader FUN_004453d0 → a fake 30×30 picture, STR# loader FUN_0048b930 → no-op, a few Win32
memory calls; any other import stops the run. fs:[0] (SEH chain) points at a small TIB via a GDT entry.
Every call of the RNG FUN_00472f30 is logged in emu.rng_log as (n, result, return address).
"""
import struct, sys
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.x86_const import *

HEAP, HEAP_SIZE = 0x10000000, 0x8000000
STACK, RET, GDT, TIB, PIC, DATA = 0x200000, 0x300000, 0x310000, 0x320000, 0x330000, 0x400000 - 0x80000


class Emu:
    def __init__(self, exe, trace=False):
        pe = pefile.PE(exe)
        base = pe.OPTIONAL_HEADER.ImageBase
        size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(base, size); mu.mem_write(base, pe.get_memory_mapped_image())
        for a, n in ((HEAP, HEAP_SIZE), (STACK, 0x100000), (RET, 0x1000), (GDT, 0x1000), (TIB, 0x1000),
                     (PIC, 0x1000), (DATA, 0x80000)):
            mu.mem_map(a, n)
        mu.mem_write(RET, b'\xf4')
        self.heap = HEAP
        self.sizes = {}
        self.hooks = {}
        self.rng_log = []
        self.unhandled = None
        stubs = RET + 0x100
        self.names = {}
        k = 0
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                stub = stubs + 8 * k; k += 1
                mu.mem_write(stub, b'\xc3')
                mu.mem_write(imp.address, struct.pack('<I', stub))
                self.names[stub] = (imp.name or b'#%d' % imp.ordinal).decode()

        def desc(b, limit, access=0xf2, flags=0xc):
            return struct.pack('<HHBBBB', limit & 0xffff, b & 0xffff, (b >> 16) & 0xff, access,
                               (flags << 4) | ((limit >> 16) & 0xf), (b >> 24) & 0xff)
        mu.mem_write(GDT, b'\0' * 8 + desc(TIB, 0xfff) + desc(0, 0xfffff, 0x92))
        mu.reg_write(UC_X86_REG_GDTR, (0, GDT, 0x18, 0))
        mu.reg_write(UC_X86_REG_FS, 0x0b)
        mu.reg_write(UC_X86_REG_SS, 0x10)
        mu.mem_write(TIB, struct.pack('<I', 0xffffffff))
        mu.mem_write(PIC + 0xc, struct.pack('<4i', 0, 0, 30, 30))

        self.on(0x4a5800, lambda e: e.ret(e.alloc(e.arg(0))))           # operator new
        self.on(0x4a57f0, lambda e: e.ret(0))                             # operator delete
        self.on(0x4453d0, lambda e: e.ret(PIC, 8))                        # picture loader (thiscall, ret 8)
        self.on(0x48b930, lambda e: e.ret(0))                             # STR# string loader
        mu.hook_add(UC_HOOK_CODE, self._dispatch)
        self.trail = []
        self.trace = trace

        def bad(uc, access, addr, size, value, _):
            print(f'  unmapped access {access} at {addr:#x} size {size} eip {uc.reg_read(UC_X86_REG_EIP):#x}',
                  file=sys.stderr)
            if self.trail: print('  trail', ' '.join(f'{a:x}' for a in self.trail[-30:]), file=sys.stderr)
            return False
        mu.hook_add(UC_HOOK_MEM_UNMAPPED, bad)

    # --- helpers -------------------------------------------------------------------------------------
    def on(self, addr, fn): self.hooks[addr] = fn
    def u32(self, a): return struct.unpack('<I', self.mu.mem_read(a, 4))[0]
    def i32(self, a): return struct.unpack('<i', self.mu.mem_read(a, 4))[0]
    def u8(self, a): return self.mu.mem_read(a, 1)[0]
    def f64(self, a): return struct.unpack('<d', self.mu.mem_read(a, 8))[0]
    def w32(self, a, v): self.mu.mem_write(a, struct.pack('<i' if v < 0 else '<I', v))
    def write(self, a, b): self.mu.mem_write(a, bytes(b))
    def esp(self): return self.mu.reg_read(UC_X86_REG_ESP)
    def arg(self, i): return self.u32(self.esp() + 4 + 4 * i)
    def ecx(self): return self.mu.reg_read(UC_X86_REG_ECX)

    def alloc(self, n):
        p = self.heap; self.heap += (max(n, 1) + 15) & ~15
        self.mu.mem_write(p, b'\0' * max(n, 1)); self.sizes[p] = n
        return p

    def ret(self, value, argbytes=0):
        esp = self.esp(); ra = self.u32(esp)
        self.mu.reg_write(UC_X86_REG_EAX, value & 0xffffffff)
        self.mu.reg_write(UC_X86_REG_ESP, esp + 4 + argbytes)
        self.mu.reg_write(UC_X86_REG_EIP, ra)

    def _dispatch(self, uc, addr, size, _):
        if self.trace:
            self.trail.append(addr)
            if len(self.trail) > 200: del self.trail[:100]
        if addr == 0x472f30:  # RNG: log n, the result is logged at return
            self._rng_pending = (self.arg(0), self.u32(self.esp()))
            return
        if self.rng_log is not None and getattr(self, '_rng_pending', None) and addr == self._rng_pending[1]:
            n, ra = self._rng_pending; self._rng_pending = None
            self.rng_log.append((n, uc.reg_read(UC_X86_REG_EAX), ra))
        fn = self.hooks.get(addr)
        if fn: fn(self); return
        name = self.names.get(addr)
        if name is not None: self._import(name)

    def cstr(self, a):
        out = bytearray()
        while True:
            b = self.u8(a)
            if not b: return out.decode('latin1')
            out.append(b); a += 1

    def set_game_dir(self, game_dir):
        """Serve CreateFileA/ReadFile/SetFilePointer/GetFileSize from the imported game folder."""
        import os
        self.game_dir = game_dir
        self.files = {}
        index = {}
        for root, _, fs in os.walk(game_dir):
            for f in fs:
                rel = os.path.relpath(os.path.join(root, f), game_dir).replace(os.sep, '/').lower()
                index[rel] = os.path.join(root, f)
        self.file_index = index

    def _import(self, name):
        if name == 'CreateFileA':
            path = self.cstr(self.arg(0)).replace('\\', '/').lstrip('./').lower()
            real = getattr(self, 'file_index', {}).get(path)
            if real is None:
                print('  CreateFileA miss', path, file=sys.stderr); self.ret(0xffffffff, 28); return
            h = 0x100 + 4 * len(self.files)
            self.files[h] = [open(real, 'rb').read(), 0]
            self.ret(h, 28)
        elif name == 'ReadFile':
            h, buf, n, nread = (self.arg(i) for i in range(4))
            data, pos = self.files[h]
            chunk = data[pos:pos + n]; self.files[h][1] = pos + len(chunk)
            self.write(buf, chunk)
            if nread: self.w32(nread, len(chunk))
            self.ret(1, 20)
        elif name == 'SetFilePointer':
            h, dist, hi, how = (self.arg(i) for i in range(4))
            dist = struct.unpack('<i', struct.pack('<I', dist))[0]
            data, pos = self.files[h]
            pos = {0: 0, 1: pos, 2: len(data)}[how] + dist
            self.files[h][1] = pos
            self.ret(pos, 16)
        elif name == 'GetFileSize':
            self.ret(len(self.files[self.arg(0)][0]), 8)
        elif name == 'CloseHandle': self.ret(1, 4)
        elif name == 'GetFileType': self.ret(1, 4)
        elif name == 'timeGetTime': self.ret(0)
        elif name == 'GlobalAlloc': self.ret(self.alloc(self.arg(1)), 8)
        elif name == 'GlobalLock': self.ret(self.arg(0), 4)
        elif name in ('GlobalUnlock', 'GlobalFree'): self.ret(0, 4)
        elif name == 'GlobalSize': self.ret(self.sizes.get(self.arg(0), 0), 4)
        elif name == 'GlobalReAlloc':
            h, n = self.arg(0), self.arg(1)
            p = self.alloc(n); old = self.sizes.get(h, 0)
            if old: self.write(p, self.mu.mem_read(h, min(old, n)))
            self.ret(p, 12)
        else:
            print('  unhandled import', name, file=sys.stderr)
            words = struct.unpack('<512I', self.mu.mem_read(self.esp(), 2048))
            print('  stack code pointers', ' '.join(f'{w:x}' for w in words if 0x401000 <= w < 0x4b8000), file=sys.stderr)
            if self.trail: print('  trail', ' '.join(f'{a:x}' for a in self.trail[-30:]), file=sys.stderr)
            self.unhandled = name
            self.mu.emu_stop()

    def call(self, addr, args=(), this=None, count=500_000_000):
        sp = STACK + 0x80000
        self.write(sp, struct.pack('<I', RET) + b''.join(struct.pack('<I', a & 0xffffffff) for a in args))
        self.mu.reg_write(UC_X86_REG_ESP, sp)
        if this is not None: self.mu.reg_write(UC_X86_REG_ECX, this)
        self.mu.emu_start(addr, RET, count=count)
        return self.mu.reg_read(UC_X86_REG_EAX)
