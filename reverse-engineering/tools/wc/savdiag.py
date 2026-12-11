#!/usr/bin/env python3
"""savdiag.py: which conflict's savings, changed by a little, makes FUNC byte-identical? (wcc386 10.5, in the emulator)

usage: savdiag.py SRC.c FUNC [--sort K] [--deltas -2,-1,1,2] [--pairs] [--jobs N]

Before register sort K (default 0, the first) of FUNC, the savings of ONE conflict (conf+0x14) is changed by d and
the object is compared with fndiff.py; this is done for every conflict and every d. --pairs then combines every
two single changes that lowered the rows (different conflicts) and tries those. A result of 0 rows says the
original source had a slightly different savings for that conflict - one more or one fewer (loop-weighted) use of
that variable or temporary - and the rest of the source is right. That is the "dose" of the "dose, then place"
lever pair (Layered Blind Rewriting, MATCHING.md section 9; same idea as the authors' 10.6 savdiag.py in the MIT
toolkit, Zenodo 10.5281/zenodo.24355304, written again here for 10.5's hooks).

Hook: the call to SortList (0x703af) at 0x619CF / 0x61AA2 in AssignConflicts; EAX is the unsorted list head there
(regswap.py hooks the same sites after the call). Savings is unsigned at +0x14; names come from wccslots.Probe.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
from multiprocessing import Pool

from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wccemu  # noqa: E402
import wccslots  # noqa: E402
import regswap  # noqa: E402

B = wccemu.BASE


class SavProbe(wccslots.Probe):
    def __init__(self, workdir, mod, fn, sortk, changes):
        super().__init__(workdir, mod)
        self.fn, self.sortk, self.changes = fn, sortk, dict(changes)
        self.nsort = 0
        self.fidx = -1
        self.info = None
        for a in regswap.CONF_SORT_CALLS:
            self.uc.hook_add(UC_HOOK_CODE, self._pre, begin=B + a, end=B + a)

    def _pre(self, uc, addr, size, _):
        fi = len(self.funcs) - 1 if self.funcs and not self.funcs[-1].get('done') else len(self.funcs)
        if fi != self.fidx:
            self.fidx, self.nsort = fi, 0
        else:
            self.nsort += 1
        if fi != self.fn or self.nsort != self.sortk:
            return
        p, i, info = self.e.r(X.UC_X86_REG_EAX), 0, []
        while p:
            nm = self.d32(p + 8)
            info.append(dict(name=self.rec(nm) if nm else None, savings=self.d32(p + 0x14)))
            if i in self.changes:
                v = self.d32(p + 0x14)
                uc.mem_write(p + 0x14, struct.pack('<I', max(0, v + self.changes[i])))
            p = self.d32(p)
            i += 1
        self.info = info


def rows(obj, func):
    out = subprocess.run([regswap.PY, os.path.join(HERE, 'fndiff.py'), 'rrr', obj, func + '_'],
                         capture_output=True, text=True).stdout
    m = re.search(r', (\d+) instruction diffs', out)
    return int(m.group(1)) if m else 9999


def one(args):
    src, func, fn, sortk, changes, work = args
    os.makedirs(work, exist_ok=True)
    mod = wccemu.prepare(src, work)
    p = SavProbe(work, mod, fn, sortk, changes)
    try:
        p.run()
    except SystemExit:
        return 9999, changes, None
    info = None
    if not changes and p.info is not None:
        info = [(p.label(x['name']) if x['name'] else '-', x['savings']) for x in p.info]
    return rows(os.path.join(work, mod + '.OBJ'), func), changes, info


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('func')
    ap.add_argument('--sort', type=int, default=0)
    ap.add_argument('--deltas', default='-2,-1,1,2')
    ap.add_argument('--pairs', action='store_true')
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    a = ap.parse_args()
    ds = [int(x) for x in a.deltas.split(',')]
    os.makedirs(os.path.join(wccemu.ROOT, '.work/pi'), exist_ok=True)
    work = tempfile.mkdtemp(prefix='savdiag.', dir=os.path.join(wccemu.ROOT, '.work/pi'))
    fn, _ = regswap.function_index(a.src, a.func, os.path.join(work, 'idx'))
    base, _, info = one((a.src, a.func, fn, a.sort, [], os.path.join(work, 'base')))
    if info is None:
        raise SystemExit('savdiag: sort %d of %s not reached' % (a.sort, a.func))
    print('%s: base %d rows; sort %d has %d conflicts' % (a.func, base, a.sort, len(info)))
    jobs = [(a.src, a.func, fn, a.sort, [(k, d)], os.path.join(work, 'j%d_%d' % (k, d + 10)))
            for k in range(len(info)) for d in ds if info[k][1] + d >= 0]
    from collections import Counter

    def show(ch):
        return ' + '.join('input %d %s savings %d%+d' % (k, info[k][0], info[k][1], d) for k, d in ch)
    with Pool(a.jobs) as P:
        res = sorted(P.map(one, jobs), key=lambda r: r[0])
        print('rows after one change:', ', '.join('%d x%d' % kv for kv in sorted(Counter(r[0] for r in res).items())))
        for r, ch, _ in res[:20]:
            print('%5d  %s' % (r, show(ch)))
        if a.pairs:
            good = [ch[0] for r, ch, _ in res if r < base]
            pj = [(a.src, a.func, fn, a.sort, [x, y], os.path.join(work, 'p%d' % n))
                  for n, (x, y) in enumerate((x, y) for i, x in enumerate(good) for y in good[i + 1:] if x[0] != y[0])]
            print('pairs: %d' % len(pj))
            pres = sorted(P.map(one, pj), key=lambda r: r[0])
            for r, ch, _ in pres[:20]:
                print('%5d  %s' % (r, show(ch)))


if __name__ == '__main__':
    main()
