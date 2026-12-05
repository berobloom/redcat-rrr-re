#!/usr/bin/env python3
"""regswap.py: would a different order of a function's register ties match the game?

usage: regswap.py SRC.c FUNC [--all-pairs] [--jobs N]

The register allocator takes conflicts in the order ConfBefore (0x61a88, called at 0x619cf and 0x61aa2) sorts
them: savings descending, ties in an order that comes from the source (wccslots.py --regs lists both). This
tool compiles SRC.c in the emulator once per exchange of two conflicts with equal savings, exchanging them in the
list the sort returns, and scores each object with fndiff against the game. With --all-pairs it exchanges any
two conflicts of a sort, ties or not.

If no exchange lowers the count, the function's register rows do not come from tie order: the source gives the
code generator different instructions (other temporaries, other savings), and declaration order cannot fix it.
Writes nothing in src/; work directories under .work/pi/."""
import argparse
import itertools
import os
import re
import struct
import subprocess
import sys
import tempfile
from collections import Counter
from multiprocessing import Pool

from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wccemu  # noqa: E402

B = wccemu.BASE
ROOT = wccemu.ROOT
PY = os.path.join(ROOT, '.work/venv/bin/python')
OPTS = ['-bt=dos', '-3r', '-s', '-ox']
FUNC_DONE = 0x5EC82                 # AssignOtherLocals ends: one per generated function
CONF_SORT_CALLS = (0x619CF, 0x61AA2)


def compile_with(src, work, fn_index, swap=None, record=False):
    """compile; in function #fn_index exchange the conflicts at sorted positions swap = (sort, i, j), 1-based i/j.
    With record, return the savings of every sort of that function instead."""
    os.makedirs(work, exist_ok=True)
    mod = wccemu.prepare(src, work)
    e = wccemu.WccEmu(work, OPTS + [mod + '.C', '-fo=' + mod + '.OBJ'])
    st = dict(f=0, k=0, sorts=[])

    def done(uc, a, s, _):
        st['f'] += 1
        st['k'] = 0

    def ret(uc, a, s, _):
        if st['f'] == fn_index:
            nodes, p = [], e.r(X.UC_X86_REG_EAX)
            while p:
                nodes.append(p)
                p = e.d32(p)
            if record:
                st['sorts'].append([e.d32(n + 0x14) for n in nodes])
            elif swap and swap[0] == st['k']:
                i, j = swap[1] - 1, swap[2] - 1
                nodes[i], nodes[j] = nodes[j], nodes[i]
                for x, y in zip(nodes, nodes[1:] + [0]):
                    uc.mem_write(x, struct.pack('<I', y))
                e.w(X.UC_X86_REG_EAX, nodes[0])
        st['k'] += 1

    e.uc.hook_add(UC_HOOK_CODE, done, begin=B + FUNC_DONE, end=B + FUNC_DONE)
    for a in CONF_SORT_CALLS:
        e.uc.hook_add(UC_HOOK_CODE, ret, begin=B + a + 5, end=B + a + 5)
    if e.run():
        raise SystemExit('regswap: compile failed')
    return st['sorts'] if record else os.path.join(work, mod + '.OBJ')


def rows(obj, func):
    r = subprocess.run([PY, os.path.join(HERE, 'fndiff.py'), 'rrr', obj, func + '_'], capture_output=True, text=True)
    m = re.search(r', (\d+) instruction diffs', r.stdout)
    return int(m.group(1)) if m else 9999


def job(args):
    src, work, fn, func, swap = args
    try:
        return rows(compile_with(src, work, fn, swap), func), swap
    except SystemExit:
        return 9998, swap


def function_index(src, func, work):
    import libmatch as L
    import objmatch as M
    obj = compile_with(src, work, -1)
    (_, recs), = list(L.modules(open(obj, 'rb').read()))
    segs = L.code_of(recs)
    names = [n.rstrip('_') for _, _, n in sorted(p for p in M.publics(recs) if p[0] in segs)]
    if func not in names:
        raise SystemExit('regswap: %s is not a code public of %s' % (func, src))
    return names.index(func), obj


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('func')
    ap.add_argument('--all-pairs', action='store_true')
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    a = ap.parse_args()
    os.makedirs(os.path.join(ROOT, '.work/pi'), exist_ok=True)
    work = tempfile.mkdtemp(prefix='regswap.', dir=os.path.join(ROOT, '.work/pi'))
    fn, obj = function_index(a.src, a.func, os.path.join(work, 'base'))
    base = rows(obj, a.func)
    sorts = compile_with(a.src, os.path.join(work, 'rec'), fn, record=True)
    swaps = []
    for k, sav in enumerate(sorts):
        for i, j in itertools.combinations(range(len(sav)), 2):
            if a.all_pairs or sav[i] == sav[j]:
                swaps.append((k, i + 1, j + 1))
    print('%s: base %d rows; %d register sorts (%s conflicts), %d exchanges' % (
        a.func, base, len(sorts), '/'.join(str(len(s)) for s in sorts), len(swaps)))
    jobs = [(a.src, os.path.join(work, 's%d_%d_%d' % s), fn, a.func, s) for s in swaps]
    with Pool(a.jobs) as p:
        res = sorted(p.map(job, jobs))
    print('rows after one exchange:', ', '.join('%d x%d' % kv for kv in sorted(Counter(n for n, _ in res).items())))
    for n, (k, i, j) in [r for r in res if r[0] < base][:15]:
        print('  %4d  sort %d: %d <-> %d (savings %d)' % (n, k + 1, i, j, sorts[k][i - 1]))


if __name__ == '__main__':
    main()
