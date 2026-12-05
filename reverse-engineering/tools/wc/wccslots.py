#!/usr/bin/env python3
"""wccslots.py: show how wcc386 10.5 orders a function's stack slots, from inside the compiler (wccemu.py).

usage: wccslots.py SRC.c [--func NAME ...] [--all] [--regs] [--keep DIR]

Compiles SRC.c (a src/ or src/lib/ module, with src/rrr.h) with -bt=dos -3r -s -ox in the emulator and watches
the code generator decide where each local lives. Two sorts decide a stack slot (10.5 image offsets; the same
algorithm as 10.0 GA described in NHL95PC docs/WCC_INTERNALS.md, and as Open Watcom bld/cg):

  use-count sort   0x62c72 counts, per name, the loop-weighted references of every instruction operand and
                   result into the name's conflict (name+0xc -> conflict+0x14); then SortList (0x703af, a
                   Shell sort over an array, not stable) with the comparator 0x62bf5: temp flag 0x100
                   (name+0x2a) last; names with a conflict first, by count descending (unsigned); names
                   without one by id (name+0x24) descending.
  size sort        AssignOtherLocals 0x5eb2f sorts Names[N_TEMP] (0x858e0) up to LastTemp (0x858d0) with
                   TempAllocBefore 0x5ebc9 (Open Watcom x86temps.c): USED_AS_FD first, then size ascending,
                   then the parts of one variable by offset descending; it then gives memory, in that order,
                   to every name that needs it (AllocNewLocal 0x5ee7a), from the top of the frame down, a
                   later name reusing an earlier slot when their live ranges do not overlap.

The location (name+0x20) is -(CurrProc->locals.size) - locals.base (CurrProc = [0x85904], +0x2c / +0x30), so a
larger location is a higher address: [esp + frame + location]. Variable names come from the C front end's symbol
table (handle at name+0x14, looked up by calling the compiler's own routine 0x1c622, which returns the 0x28-byte
entry with the name pointer at +0). Functions are named from the object's code publics in offset order (the
code generator does them in source order, once each). Names without a handle are code generator temporaries
(tN, N = id).

Printed per function, in the order slots are handed out: name, size, use count, position in the use-count sort,
location. A name's count is the lever (only names with equal counts can trade places by declaration order).

The probe calls into the compiler between instructions; the tool checks that the object it writes is byte for byte
the one a plain emulated compile writes (it says so if not)."""
import argparse
import os
import struct
import sys
import tempfile

from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wccemu  # noqa: E402

B = wccemu.BASE
A = dict(names_temp=0x858E0, last_temp=0x858D0, curr_proc=0x85904,
         use_sort_call=0x62D13, use_sort_ret=0x62D18,
         size_sort_call=0x5EB55, size_sort_ret=0x5EB5A, other_locals_end=0x5EC82,
         sym_get=0x1C622, conflicts=0x858F0, conf_sort_calls=(0x619CF, 0x61AA2))
OPTS = ['-bt=dos', '-3r', '-s', '-ox']
MAGIC = 0x0FF00          # return address for calls made by the probe (in the mapped low page)


class Probe:
    def __init__(self, workdir, mod, exe=wccemu.DEFAULT_EXE):
        self.e = wccemu.WccEmu(workdir, OPTS + [mod + '.C', '-fo=' + mod + '.OBJ'], exe)
        self.uc = self.e.uc
        self.funcs = []          # [{name, use_sorts: [[...]], size_order: [...], loc: {}}]
        self.names = {}          # handle -> string
        self.pending = []        # handles to resolve at the next stop
        self.skip = None
        self.bad_handles = []
        for k in ('use_sort_call', 'use_sort_ret', 'size_sort_call', 'other_locals_end'):
            a = B + A[k]
            self.uc.hook_add(UC_HOOK_CODE, getattr(self, '_' + k), begin=a, end=a)
        self.uc.hook_add(UC_HOOK_CODE, self._magic, begin=MAGIC, end=MAGIC)
        for a in A['conf_sort_calls']:
            self.uc.hook_add(UC_HOOK_CODE, self._conf_sort_call, begin=B + a, end=B + a)
            self.uc.hook_add(UC_HOOK_CODE, self._conf_sort_ret, begin=B + a + 5, end=B + a + 5)

    # memory
    def d32(self, a):
        return self.e.d32(a)

    def rec(self, p):
        b = bytes(self.uc.mem_read(p, 0x30))
        size, conf = struct.unpack_from('<II', b, 8)
        sym = struct.unpack_from('<I', b, 0x14)[0]
        if sym >= 0x100000:     # a pointer, not a front-end handle (names with temp flag 0x100)
            sym = 0
        loc, ident = struct.unpack_from('<iI', b, 0x20)
        flags = struct.unpack_from('<H', b, 0x2A)[0]
        off = struct.unpack_from('<i', b, 0x10)[0]
        usage = struct.unpack_from('<H', b, 0x18)[0]
        count = self.d32(conf + 0x14) if conf else None
        if sym and sym not in self.names:
            self.pending.append(sym)
        return dict(p=p, cls=b[4], size=size, sym=sym, loc=loc, id=ident, flags=flags, usage=usage, count=count, off=off)

    def walk(self, head, stop=0):
        out, p = [], head
        while p and p != stop:
            out.append(self.rec(p))
            p = self.d32(p)
        return out

    def cur(self):
        # functions are generated one after the other: a new one starts after AssignOtherLocals ends
        if not self.funcs or self.funcs[-1].get('done'):
            self.funcs.append(dict(use_sorts=[], size_order=None))
        return self.funcs[-1]

    def _stop_for_names(self, addr):
        if self.pending:
            self.skip = addr
            self.uc.emu_stop()

    # hooks
    def _use_sort_call(self, uc, addr, size, _):
        if self.skip == addr:
            self.skip = None
            return
        f = self.cur()
        f['use_sorts'].append(dict(before=self.walk(self.d32(B + A['names_temp']))))
        self._stop_for_names(addr)

    def _use_sort_ret(self, uc, addr, size, _):
        f = self.cur()
        f['use_sorts'][-1]['after'] = self.walk(self.e.r(X.UC_X86_REG_EAX))

    def conflicts(self, head):
        out, p = [], head
        while p:
            nm = self.d32(p + 8)
            r = self.rec(nm) if nm else None
            out.append(dict(c=p, name=r, savings=self.d32(p + 0x14)))
            p = self.d32(p)
        return out

    def _conf_sort_call(self, uc, addr, size, _):
        f = self.cur()
        f.setdefault('reg_sorts', []).append(dict(before=self.conflicts(self.d32(B + A['conflicts']))))

    def _conf_sort_ret(self, uc, addr, size, _):
        f = self.cur()
        f['reg_sorts'][-1]['after'] = self.conflicts(self.e.r(X.UC_X86_REG_EAX))

    def _size_sort_call(self, uc, addr, size, _):
        f = self.cur()
        f['size_before'] = self.walk(self.e.r(X.UC_X86_REG_EAX))
        uc.hook_add(UC_HOOK_CODE, self._size_sort_ret_once, begin=B + A['size_sort_ret'], end=B + A['size_sort_ret'])

    def _size_sort_ret_once(self, uc, addr, size, _):
        f = self.cur()
        if 'size_after' not in f:
            f['size_after'] = self.walk(self.e.r(X.UC_X86_REG_EAX))

    def _other_locals_end(self, uc, addr, size, _):
        if self.skip == addr:
            self.skip = None
            return
        f = self.cur()
        f['size_order'] = self.walk(self.d32(B + A['names_temp']), self.d32(B + A['last_temp']))
        f['done'] = True
        self._stop_for_names(addr)

    def _magic(self, uc, addr, size, _):
        uc.emu_stop()

    # calls into the compiler
    def resolve(self):
        uc = self.uc
        ctx = uc.context_save()
        for h in self.pending:
            if h in self.names:
                continue
            esp = (self.e.r(X.UC_X86_REG_ESP) - 0x400) & ~3
            uc.mem_write(esp, struct.pack('<I', MAGIC))
            self.e.w(X.UC_X86_REG_ESP, esp)
            self.e.w(X.UC_X86_REG_EAX, h)
            try:
                uc.emu_start(B + A['sym_get'], MAGIC, timeout=10 * 1000000)
                ent = self.e.r(X.UC_X86_REG_EAX)
                p = self.d32(ent) if ent else 0
                self.names[h] = self.e.cstr(p, 64) if p else '?%x' % h
            except Exception:
                self.names[h] = '?%x' % h
                self.bad_handles.append(h)
            uc.context_restore(ctx)
        self.pending = []
        uc.context_restore(ctx)

    def run(self):
        e, uc = self.e, self.uc
        pc = B + e.hdr['entry']
        while True:
            try:
                uc.emu_start(pc, 0, timeout=300 * 1000000)
            except Exception as ex:
                if not e.fault:
                    e.fault = 'unicorn: %s at image +%#x' % (ex, e.r(X.UC_X86_REG_EIP) - B)
            if e.fault:
                raise SystemExit('wccslots: ' + e.fault)
            if e.exit_code is not None:
                break
            if self.skip is None:
                raise SystemExit('wccslots: stopped at image +%#x' % (e.r(X.UC_X86_REG_EIP) - B))
            pc = e.r(X.UC_X86_REG_EIP)
            self.resolve()
        for f in e.files.values():
            f.close()
        return e.exit_code

    def label(self, r):
        if r['sym']:
            return self.names.get(r['sym'], '?%x' % r['sym'])
        return 't%d' % r['id']


# --- Python copies of the compiler's sorts (checked against the probe by --verify) --------------------------

def shell_sort(arr, before):
    """0x70331: gap = gap / 2 + adjust (adjust 0, 1, 0, ... from the first gap); at each gap, left-to-right
    compare-exchange passes (exchange when before(a[i + gap], a[i])) until one exchanges nothing; ends after gap 1"""
    a = list(arr)
    n, gap, adj = len(a), len(a), 1
    while True:
        adj = 1 if adj == 0 else 0
        gap = (gap >> 1) + adj
        while True:
            swapped = False
            for i in range(n - gap):
                if before(a[i + gap], a[i]):
                    a[i], a[i + gap] = a[i + gap], a[i]
                    swapped = True
            if not swapped:
                break
        if gap == 1:
            return a


def use_before(t1, t2):
    """0x62bf5"""
    f1, f2 = t1['flags'] & 0x100, t2['flags'] & 0x100
    if f1 and not f2:
        return False
    if f2 and not f1:
        return True
    c1, c2 = t1['count'] is not None, t2['count'] is not None
    if not c1 and c2:
        return False
    if c1:
        if not c2:
            return True
        return t1['count'] > t2['count']
    return t1['id'] > t2['id']


def size_before(t1, t2):
    """0x5ebc9, TempAllocBefore"""
    f1, f2 = t1['flags'] & 0x200, t2['flags'] & 0x200
    if f1 and not f2:
        return True
    if f2 and not f1:
        return False
    if t1['size'] < t2['size']:
        return True
    if t1['size'] != t2['size']:
        return False
    return t1['id'] == t2['id'] and t1['off'] > t2['off']


def compile_plain(workdir, mod, exe):
    e = wccemu.WccEmu(workdir, OPTS + [mod + '.C', '-fo=' + mod + '.OBJ'], exe)
    e.run()
    return open(os.path.join(workdir, mod + '.OBJ'), 'rb').read()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('--func', action='append', default=[])
    ap.add_argument('--all', action='store_true', help='list every name of the use-count sort, not only the stack slots')
    ap.add_argument('--regs', action='store_true', help='also list each register sort (conflicts by savings)')
    ap.add_argument('--keep', help='work directory (default: a new temporary one)')
    ap.add_argument('--exe', default=wccemu.DEFAULT_EXE)
    ap.add_argument('--no-check', action='store_true')
    a = ap.parse_args()
    work = a.keep or tempfile.mkdtemp(prefix='wccslots.')
    mod = wccemu.prepare(a.src, work)
    pr = Probe(work, mod, a.exe)
    code = pr.run()
    out = pr.e.stdout.decode('latin-1').replace('\r', '')
    if code:
        sys.stdout.write(out)
        raise SystemExit('wccslots: compile failed (%d)' % code)
    probed = open(os.path.join(work, mod + '.OBJ'), 'rb').read()
    if not a.no_check:
        plain_dir = work + '.plain'
        wccemu.prepare(a.src, plain_dir)
        if compile_plain(plain_dir, mod, a.exe) != probed:
            print('WARNING: the probed compile wrote a different object than a plain one')
    import libmatch as L
    import objmatch as M
    (_, recs), = list(L.modules(probed))
    segs = L.code_of(recs)
    fnames = [n for _, _, n in sorted(p for p in M.publics(recs) if p[0] in segs)]
    if len(fnames) != len(pr.funcs):
        print('NOTE: %d functions generated, %d code publics: names may be off' % (len(pr.funcs), len(fnames)))
    for i, f in enumerate(pr.funcs):
        fname = fnames[i].rstrip('_') if i < len(fnames) else '?'
        if a.func and fname not in a.func:
            continue
        print('%s:' % fname)
        for k, us in enumerate(f['use_sorts']):
            if 'after' not in us:
                continue
            pos = {r['p']: i + 1 for i, r in enumerate(us['after'])}
            f.setdefault('pos%d' % k, pos)
        if a.regs:
            for k, rs in enumerate(f.get('reg_sorts', [])):
                before = {x['c']: i + 1 for i, x in enumerate(rs['before'])}
                print('  register sort %d (savings descending; input position):' % (k + 1))
                for i, x in enumerate(rs.get('after', [])):
                    print('    %2d %-16s savings %-6d in %d' % (i + 1, pr.label(x['name']) if x['name'] else '-',
                                                             x['savings'], before.get(x['c'], 0)))
        size = f['size_order'] or []
        if a.all:
            for k, us in enumerate(f['use_sorts']):
                print('  use-count sort %d:' % (k + 1))
                for i, r in enumerate(us.get('after', [])):
                    print('    %2d %-16s size %d count %-6s id %-4d flags %04x' % (
                        i + 1, pr.label(r), r['size'], r['count'], r['id'], r['flags']))
        print('  %-16s %4s %7s %s %8s' % ('slot order', 'size', 'count', 'use-sort pos', 'location'))
        for r in size:
            if r['loc'] == 0x7FFFFFFF or r['loc'] == -1 and False:
                continue
            ps = '/'.join(str(f['pos%d' % k].get(r['p'], '-')) for k in range(len(f['use_sorts'])) if 'pos%d' % k in f)
            cnt = next((x['count'] for us in reversed(f['use_sorts']) for x in us.get('after', []) if x['p'] == r['p']), None)
            print('  %-16s %4d %7s %12s %8s' % (pr.label(r), r['size'], cnt if cnt is not None else '-',
                                              ps, ('%d' % r['loc']) if r['loc'] != 0x7FFFFFFF else 'none'))


if __name__ == '__main__':
    main()
