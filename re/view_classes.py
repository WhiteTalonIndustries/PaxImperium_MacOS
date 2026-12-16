#!/usr/bin/env python3
"""Recover the serialized field layout of every VIEW pane class from the Ghidra decompilation.

    python3 re/view_classes.py <pax2_decomp.c> <Pax Imperia.exe>      (needs pefile)

How it works (see docs/FORMATS.md):
  FUN_00472ff0(class_id, factory) registers each class. A factory allocates the object, calls the
  constructor and returns `obj + 2` (the stream interface). The constructor stores that interface's
  vtable at param_1[2]; slot 2 of it is the reader (slot 3 the writer). Readers call base-class
  readers first, then stream methods on param_1: +0x28 u32, +0x34 u8, FUN_00443dc0 point (2 x i32).
Unknown stream ops are printed verbatim so they can be added to OPS.
"""
import re, struct, sys
import pefile

OPS = {'0x28': 'u32', '0x34': 'u8', '0x2c': 'u16?', '0x30': 'u16?', '0x38': '??', '0x24': 'bytes?'}
POINT_READERS = {'FUN_00443dc0'}


def load_funcs(path):
    funcs, cur, buf = {}, None, []
    for line in open(path, encoding='latin1'):
        m = re.match(r'// ==== (\S+) @ ([0-9a-f]+)', line)
        if m:
            if cur: funcs[cur] = ''.join(buf)
            cur, buf = int(m.group(2), 16), []
        else:
            buf.append(line)
    if cur: funcs[cur] = ''.join(buf)
    return funcs


def main():
    funcs = load_funcs(sys.argv[1])
    for extra in sys.argv[3:]:  # supplementary decompiles (re/ghidra/DecompAt.java)
        funcs.update(load_funcs(extra))
    pe = pefile.PE(sys.argv[2]); ib = pe.OPTIONAL_HEADER.ImageBase
    dword = lambda va: struct.unpack('<I', pe.get_data(va - ib, 4))[0]

    regs = []
    for body in funcs.values():
        regs += [(int(c, 16) if c.startswith('0x') else int(c), int(f, 16))
                 for c, f in re.findall(r'FUN_00472ff0\((0x[0-9a-f]+|\d+),FUN_([0-9a-f]+)\)', body)]

    def reader_of(factory):
        body = funcs.get(factory, '')
        # the factory returns the stream interface: `return puVar1 + k;` -> vtable stored at [k]
        m = re.search(r'return \w+ \+ (0x[0-9a-f]+|\d+);', body)
        k = m.group(1) if m else '2'
        k = re.escape(k)
        ctors = [int(x, 16) for x in re.findall(r'= (?:\([^)]*\))?FUN_([0-9a-f]+)\(\w+\)', body)]
        for c in ctors:
            cb = funcs.get(c, '')
            vts = re.findall(r'param_1\[' + k + r'\] = &PTR_(?:FUN|LAB)_([0-9a-f]+);', cb)
            if vts:
                return dword(int(vts[-1], 16) + 8)
        # constructor inlined into the factory
        vts = re.findall(r'\w+\[' + k + r'\] = &PTR_(?:FUN|LAB)_([0-9a-f]+);', body)
        if vts:
            return dword(int(vts[-1], 16) + 8)
        return None

    def expand(fn, depth=0):
        body = funcs.get(fn)
        if body is None:
            return [f'?? FUN_{fn:08x} (not decompiled)']
        out = []
        for line in body.splitlines():
            if '__thiscall' in line or '__fastcall' in line:
                continue
            m = re.search(r'\(\*\*\(code \*\*\)\(\*(?:param_[12]|piVar\d+) \+ (0x[0-9a-f]+)\)\)\((.*)\);', line)
            if m:
                out.append(f"{OPS.get(m.group(1), 'op' + m.group(1))}  -> {m.group(2)}")
                continue
            m = re.search(r'(FUN_[0-9a-f]+)\(([^;]*?),param_[12]\);', line)
            if m:
                name, arg = m.group(1), m.group(2)
                if name in POINT_READERS:
                    out.append(f'point -> {arg}')
                elif depth < 8:
                    out.append(f'[base {name}]')
                    out += ['  ' + x for x in expand(int(name[4:], 16), depth + 1)]
                continue
            if 'param_1' in line and ('FUN_' in line or 'code' in line) and 'return' not in line:
                out.append('?? ' + line.strip())
        return out

    def size(ops):
        n = 0
        for o in ops:
            o = o.strip()
            n += 4 if o.startswith('u32') else 1 if o.startswith('u8') else 8 if o.startswith('point') else 0
        return n

    for cls, fac in sorted(regs):
        rd = reader_of(fac)
        print(f'== class {cls} (0x{cls:x}) factory FUN_{fac:08x} reader ' + (f'FUN_{rd:08x}' if rd else '?'))
        if rd:
            ops = expand(rd)
            for o in ops: print('   ', o)
            print(f'    => fixed bytes after class id: {size(ops)}  (+4 class id = {size(ops) + 4})')


if __name__ == '__main__':
    main()
