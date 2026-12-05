#!/usr/bin/env python3
"""wccemu.py: run Watcom C 10.5/10.6 wcc386 (BINW/WCC386.EXE) in the unicorn CPU emulator, without Wine or DOS.

usage: wccemu.py [--exe WCC386.EXE] [--root DIR] [--trace-dos] -- ARGS...
       e.g. wccemu.py --root .work/pi/x -- -bt=dos -3r -s -ox X.C -fo=X.OBJ

WCC386.EXE is three programs in one file: an MZ stub, a small OS/2 LX loader, and the compiler itself in Watcom's
"CF" format, a flat 32-bit image linked at 0. The CF header sits at the MZ header size (e_cparhdr * 16):
+0 'CF', +4 file offset of the image, +8 its size, +C relocation table (inside the image), +10 memory to
allocate, +14 entry point. The relocation table is runs of: word count (0 ends), dword offset written high word
first, count-1 word deltas; each dword at such an offset gets the load base added.

The loader enters the program with EBX = load base (low word = CS), AH = 1 (OS/2 host), ESI = entry, EDI = a start
block [program name, argument string, environment, flag pointer, 0]. Every system call goes through one stub,
`push ebp; call fword [handler]; pop ebp; ret` (10.5 and 10.6: image +0x33BC4), with DOS int 21h register
conventions (carry = error); the program ends through the `retf` 2 bytes before it. This file hooks the stub and
does the int 21h functions in Python, files resolving case-insensitively under ROOT (drive C:).

Written for this project from the description of the same compiler family in NHL95PC's docs/WCC_INTERNALS.md
(github.com/abdulahmad/NHL95PC, wcc386 10.0 GA); none of that project's code is used. Other tools import WccEmu and
add hooks to watch the code generator (wccslots.py)."""
import argparse
import fnmatch
import os
import struct
import sys
import time

import unicorn as U
from unicorn import x86_const as X

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..'))
DEFAULT_EXE = os.path.join(ROOT, '.work/watcom/dos/C/WATCOM/BINW/WCC386.EXE')
H_DIR = os.path.join(ROOT, '.work/watcom/dos/C/WATCOM/H')

GDT = 0x1000
INFO = 0x10000
STACK_LO, STACK_HI = 0x100000, 0x400000
BASE = 0x400000
HEAP_LO, HEAP_HI = 0x1000000, 0x10000000

# image size -> (int 21h stub, exit retf), image offsets
STUBS = {
    0x88106: (0x33BC4, 0x33BC2),    # 10.5 (Jul 1995)
    0x88192: (0x33BC4, 0x33BC2),    # 10.6 (Feb 1996)
}


def cf_header(d):
    at = struct.unpack_from('<H', d, 8)[0] * 16
    sig, foff, size, reloc, mem, entry = struct.unpack_from('<6I', d, at)
    if sig != 0x4643:
        raise SystemExit('wccemu: no CF header at %#x' % at)
    return dict(file_off=foff, size=size, reloc=reloc, mem=mem, entry=entry)


def cf_load(path, base):
    d = open(path, 'rb').read()
    h = cf_header(d)
    img = bytearray(max(h['mem'], h['size']))
    img[:h['size']] = d[h['file_off']:h['file_off'] + h['size']]
    i = h['reloc']
    while True:
        cnt = struct.unpack_from('<H', img, i)[0]
        i += 2
        if not cnt:
            break
        hi, lo = struct.unpack_from('<HH', img, i)
        i += 4
        off = (hi << 16) | lo
        for k in range(cnt):
            if k:
                off += struct.unpack_from('<H', img, i)[0]
                i += 2
            v = struct.unpack_from('<I', img, off)[0]
            struct.pack_into('<I', img, off, (v + base) & 0xFFFFFFFF)
    return h, img


def gdt_entry(base, limit, access, flags):
    e = (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) | ((access & 0xFF) << 40) | (((limit >> 16) & 0xF) << 48)
    e |= ((flags & 0xF) << 52) | (((base >> 24) & 0xFF) << 56)
    return struct.pack('<Q', e)


class WccEmu:
    def __init__(self, root, args, exe=DEFAULT_EXE, env=None, fill=None):
        """fill: a byte for memory the compiler gets without setting it (allocator blocks, stack), instead of
        zeros: what a DOS session leaves behind after earlier programs (NHL95PC WCC_INTERNALS: BlkTooBig reads
        an instruction id NewIns never sets)"""
        self.fill = fill
        h, img = cf_load(exe, BASE)
        if h['size'] not in STUBS:
            raise SystemExit('wccemu: unknown compiler image size %#x' % h['size'])
        self.hdr = h
        self.int21_at, self.exit_at = (BASE + x for x in STUBS[h['size']])
        self.root = os.path.abspath(root)
        self.stdout = bytearray()
        self.files = {}
        self.searches = {}
        self.next_handle = 5
        self.heap = HEAP_LO
        self.exit_code = None
        self.fault = None
        self.trace_dos = False
        uc = self.uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(0, 0x100000)
        uc.mem_map(STACK_LO, STACK_HI - STACK_LO)
        uc.mem_map(BASE, (len(img) + 0xFFFF) & ~0xFFFF)
        uc.mem_map(HEAP_LO, HEAP_HI - HEAP_LO)
        uc.mem_write(BASE, bytes(img))
        if fill is not None:
            uc.mem_write(STACK_LO, bytes([fill]) * (STACK_HI - STACK_LO))
        uc.mem_write(GDT, b'\0' * 8 + gdt_entry(0, 0xFFFFF, 0x9A, 0xC) + gdt_entry(0, 0xFFFFF, 0x92, 0xC))
        uc.reg_write(X.UC_X86_REG_GDTR, (0, GDT, 3 * 8 - 1, 0))
        uc.hook_add(U.UC_HOOK_CODE, self._int21, begin=self.int21_at, end=self.int21_at)
        uc.hook_add(U.UC_HOOK_CODE, self._exit, begin=self.exit_at, end=self.exit_at)
        uc.hook_add(U.UC_HOOK_MEM_UNMAPPED | U.UC_HOOK_MEM_PROT, self._fault)
        for r in (X.UC_X86_REG_SS, X.UC_X86_REG_DS, X.UC_X86_REG_ES, X.UC_X86_REG_FS, X.UC_X86_REG_GS):
            uc.reg_write(r, 0x10)
        env = env if env is not None else {'PATH': 'C:\\', 'INCLUDE': 'C:\\H', 'WATCOM': 'C:\\'}
        envb = b''.join(('%s=%s' % kv).encode() + b'\0' for kv in env.items()) + b'\0'
        prog = b'C:\\WCC386.EXE\0'
        argb = ' '.join(args).encode() + b'\0\0'
        p_env = INFO
        p_prog = p_env + len(envb)
        p_args = p_prog + len(prog)
        p_flag = (p_args + len(argb) + 15) & ~15
        p_start = p_flag + 16
        uc.mem_write(p_env, envb + prog + argb)
        uc.mem_write(p_start, struct.pack('<5I', p_prog, p_args, p_env, p_flag, 0))
        self.w(X.UC_X86_REG_ESP, STACK_HI - 0x100)
        self.w(X.UC_X86_REG_EAX, 0x100)
        self.w(X.UC_X86_REG_EBX, BASE | 0x08)
        self.w(X.UC_X86_REG_ECX, p_start + 32)
        self.w(X.UC_X86_REG_EDX, 0)
        self.w(X.UC_X86_REG_EDI, p_start)
        self.w(X.UC_X86_REG_ESI, BASE + h['entry'])
        self.w(X.UC_X86_REG_EBP, 0)
        self.w(X.UC_X86_REG_EFLAGS, 0x202)

    # helpers
    def r(self, reg):
        return self.uc.reg_read(reg)

    def w(self, reg, v):
        self.uc.reg_write(reg, v & 0xFFFFFFFF)

    def d32(self, addr):
        return struct.unpack('<I', self.uc.mem_read(addr, 4))[0]

    def cstr(self, addr, n=260):
        b = bytes(self.uc.mem_read(addr, n))
        return (b[:b.index(0)] if 0 in b else b).decode('latin-1')

    def host(self, dos, create=False):
        p = dos.replace('/', '\\')
        if len(p) >= 2 and p[1] == ':':
            p = p[2:]
        parts = [x for x in p.split('\\') if x and x != '.']
        cur = self.root
        for k, part in enumerate(parts):
            if part == '..':
                cur = os.path.dirname(cur) if cur != self.root else cur
                continue
            try:
                hit = [n for n in os.listdir(cur) if n.upper() == part.upper()]
            except OSError:
                return None
            if hit:
                cur = os.path.join(cur, hit[0])
            elif create and k == len(parts) - 1:
                cur = os.path.join(cur, part)
            else:
                return None
        return cur

    def ok(self):
        self.w(X.UC_X86_REG_EFLAGS, self.r(X.UC_X86_REG_EFLAGS) & ~1)

    def err(self, code):
        self.w(X.UC_X86_REG_EAX, code)
        self.w(X.UC_X86_REG_EFLAGS, self.r(X.UC_X86_REG_EFLAGS) | 1)

    # hooks
    def _exit(self, uc, addr, size, _):
        self.exit_code = self.r(X.UC_X86_REG_EAX) & 0xFF
        uc.emu_stop()

    def _fault(self, uc, access, addr, size, value, _):
        self.fault = 'memory fault: access %d at %#x (eip image +%#x)' % (access, addr, self.r(X.UC_X86_REG_EIP) - BASE)
        return False

    def _int21(self, uc, addr, size, _):
        eax = self.r(X.UC_X86_REG_EAX)
        ah, al = (eax >> 8) & 0xFF, eax & 0xFF
        if self.trace_dos:
            sys.stderr.write('int21 %02X al=%02X ebx=%x ecx=%x edx=%x\n' % (
                ah, al, self.r(X.UC_X86_REG_EBX), self.r(X.UC_X86_REG_ECX), self.r(X.UC_X86_REG_EDX)))
        fn = getattr(self, 'dos_%02X' % ah, None)
        if fn is None:
            self.fault = 'int 21h AH=%02Xh not emulated' % ah
            uc.emu_stop()
            return
        fn(al)
        esp = self.r(X.UC_X86_REG_ESP)
        self.w(X.UC_X86_REG_ESP, esp + 4)
        self.w(X.UC_X86_REG_EIP, self.d32(esp))

    # int 21h
    def _new(self, f):
        h = self.next_handle
        self.next_handle += 1
        self.files[h] = f
        return h

    def _bx(self):
        return self.r(X.UC_X86_REG_EBX) & 0xFFFF

    def dos_3C(self, al):
        p = self.host(self.cstr(self.r(X.UC_X86_REG_EDX)), create=True)
        try:
            f = open(p, 'w+b')
        except (OSError, TypeError):
            return self.err(3)
        self.w(X.UC_X86_REG_EAX, self._new(f))
        self.ok()

    def dos_3D(self, al):
        p = self.host(self.cstr(self.r(X.UC_X86_REG_EDX)))
        if p is None or not os.path.isfile(p):
            return self.err(2)
        self.w(X.UC_X86_REG_EAX, self._new(open(p, 'rb' if (al & 3) == 0 else 'r+b')))
        self.ok()

    def dos_3E(self, al):
        f = self.files.pop(self._bx(), None)
        if f:
            f.close()
        self.ok()

    def dos_3F(self, al):
        h = self._bx()
        f = self.files.get(h)
        if h != 0 and f is None:
            return self.err(6)
        data = f.read(self.r(X.UC_X86_REG_ECX)) if f else b''
        self.uc.mem_write(self.r(X.UC_X86_REG_EDX), data)
        self.w(X.UC_X86_REG_EAX, len(data))
        self.ok()

    def dos_40(self, al):
        h, n = self._bx(), self.r(X.UC_X86_REG_ECX)
        data = bytes(self.uc.mem_read(self.r(X.UC_X86_REG_EDX), n)) if n else b''
        if h in (1, 2):
            self.stdout += data
        else:
            f = self.files.get(h)
            if f is None:
                return self.err(6)
            if n:
                f.write(data)
            else:
                f.truncate()
        self.w(X.UC_X86_REG_EAX, n)
        self.ok()

    def dos_41(self, al):
        p = self.host(self.cstr(self.r(X.UC_X86_REG_EDX)))
        if p is None or not os.path.isfile(p):
            return self.err(2)
        os.remove(p)        # only files the compiler itself made under ROOT
        self.ok()

    def dos_42(self, al):
        f = self.files.get(self._bx())
        if f is None:
            return self.err(6)
        off = ((self.r(X.UC_X86_REG_ECX) << 16) + (self.r(X.UC_X86_REG_EDX) & 0xFFFF)) & 0xFFFFFFFF
        if off & 0x80000000:
            off -= 1 << 32
        pos = f.seek(off, al)
        self.w(X.UC_X86_REG_EAX, pos)
        self.w(X.UC_X86_REG_EDX, (self.r(X.UC_X86_REG_EDX) & ~0xFFFF) | (pos >> 16))
        self.ok()

    def dos_44(self, al):
        if al != 0:
            return self.err(1)
        h = self._bx()
        if h not in (0, 1, 2) and h not in self.files:
            return self.err(6)
        self.w(X.UC_X86_REG_EDX, 0x80 if h in (0, 1, 2) else 0)
        self.ok()

    def dos_48(self, al):
        n = self.r(X.UC_X86_REG_EBX)
        at = (self.heap + 0xFFFF) & ~0xFFFF
        if at + n > HEAP_HI:
            return self.err(8)
        self.heap = at + n
        if self.fill is not None:
            self.uc.mem_write(at, bytes([self.fill]) * n)
        self.w(X.UC_X86_REG_EAX, at)
        self.ok()

    def _dta(self, dta, path):
        st = os.stat(path)
        t = time.localtime(st.st_mtime)
        ftime = (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2)
        fdate = ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday
        attr = 0x10 if os.path.isdir(path) else 0x20
        name = os.path.basename(path).upper().encode()[:12] + b'\0'
        self.uc.mem_write(dta + 0x15, struct.pack('<BHHI', attr, ftime, fdate, st.st_size if attr == 0x20 else 0) + name)

    def dos_4E(self, al):
        dta = self.r(X.UC_X86_REG_EBX)
        pat = self.cstr(self.r(X.UC_X86_REG_EDX)).replace('/', '\\')
        d, _, name = pat.rpartition('\\')
        hd = self.host(d) if d else self.root
        hits = []
        if hd and os.path.isdir(hd):
            hits = sorted(os.path.join(hd, n) for n in os.listdir(hd) if fnmatch.fnmatch(n.upper(), name.upper()))
            if not self.r(X.UC_X86_REG_ECX) & 0x10:
                hits = [x for x in hits if os.path.isfile(x)]
        if not hits:
            self.uc.mem_write(dta, struct.pack('<i', -1))
            return self.err(2)
        sh = len(self.searches) + 1
        self.searches[sh] = hits[1:]
        self.uc.mem_write(dta, struct.pack('<I', sh))
        self._dta(dta, hits[0])
        self.ok()

    def dos_4F(self, al):
        dta = self.r(X.UC_X86_REG_EDX)
        sh = struct.unpack('<i', self.uc.mem_read(dta, 4))[0]
        if al != 0:
            self.searches.pop(sh, None)
            return self.ok()
        rest = self.searches.get(sh)
        if not rest:
            return self.err(18)
        self._dta(dta, rest.pop(0))
        self.ok()

    def dos_60(self, al):
        p = self.cstr(self.r(X.UC_X86_REG_EDX)).replace('/', '\\')
        if len(p) >= 2 and p[1] == ':':
            p = p[2:]
        out = []
        for x in p.split('\\'):
            if x in ('', '.'):
                continue
            if x == '..':
                if out:
                    out.pop()
            else:
                out.append(x)
        full = ('C:\\' + '\\'.join(out)).encode() + b'\0'
        if len(full) > self.r(X.UC_X86_REG_ECX):
            return self.err(111)
        self.uc.mem_write(self.r(X.UC_X86_REG_EBX), full)
        self.ok()

    def dos_19(self, al):
        self.w(X.UC_X86_REG_EAX, 3)
        self.ok()

    def dos_47(self, al):
        self.uc.mem_write(self.r(X.UC_X86_REG_ESI), b'\0')
        self.ok()

    def dos_2A(self, al):
        self.w(X.UC_X86_REG_EAX, (self.r(X.UC_X86_REG_EAX) & ~0xFF) | 3)
        self.w(X.UC_X86_REG_ECX, (self.r(X.UC_X86_REG_ECX) & ~0xFFFF) | 1996)
        self.w(X.UC_X86_REG_EDX, (self.r(X.UC_X86_REG_EDX) & ~0xFFFF) | (6 << 8) | 1)
        self.ok()

    def dos_2C(self, al):
        self.w(X.UC_X86_REG_ECX, (self.r(X.UC_X86_REG_ECX) & ~0xFFFF) | (12 << 8))
        self.w(X.UC_X86_REG_EDX, self.r(X.UC_X86_REG_EDX) & ~0xFFFF)
        self.ok()

    def run(self, max_seconds=120):
        t = time.time()
        try:
            self.uc.emu_start(BASE + self.hdr['entry'], 0, timeout=int(max_seconds * 1e6))
        except U.UcError as e:
            if not self.fault:
                self.fault = 'unicorn: %s at image +%#x' % (e, self.r(X.UC_X86_REG_EIP) - BASE)
        self.seconds = time.time() - t
        for f in self.files.values():
            f.close()
        self.files.clear()
        if self.fault:
            raise SystemExit('wccemu: ' + self.fault)
        if self.exit_code is None:
            raise SystemExit('wccemu: did not exit (timeout?) at image +%#x' % (self.r(X.UC_X86_REG_EIP) - BASE))
        return self.exit_code


def prepare(src, workdir):
    """lay out a src/ module for the emulator: WORKDIR/<MOD>.C, WORKDIR/RRR.H, WORKDIR/H -> Watcom's headers"""
    os.makedirs(workdir, exist_ok=True)
    mod = os.path.splitext(os.path.basename(src))[0].upper()
    open(os.path.join(workdir, mod + '.C'), 'w').write(open(src).read())
    open(os.path.join(workdir, 'RRR.H'), 'w').write(open(os.path.join(ROOT, 'src/rrr.h')).read())
    for f in (mod + '.C', 'RRR.H'):        # a fixed time: the object records the files' dates
        os.utime(os.path.join(workdir, f), (820497600, 820497600))
    if not os.path.exists(os.path.join(workdir, 'H')):
        os.symlink(H_DIR, os.path.join(workdir, 'H'))
    return mod


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', default=DEFAULT_EXE)
    ap.add_argument('--root', default='.')
    ap.add_argument('--trace-dos', action='store_true')
    ap.add_argument('--fill', type=lambda v: int(v, 0))
    ap.add_argument('args', nargs='*')
    a = ap.parse_args()
    emu = WccEmu(a.root, a.args, a.exe, fill=a.fill)
    emu.trace_dos = a.trace_dos
    code = emu.run()
    sys.stdout.write(emu.stdout.decode('latin-1').replace('\r', ''))
    sys.stderr.write('exit %d, %.2fs\n' % (code, emu.seconds))
    sys.exit(code)


if __name__ == '__main__':
    main()
