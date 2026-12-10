#!/usr/bin/env python3
"""regorder.py: can ANY register-allocation order of a function's conflicts match the game?

usage: regorder.py SRC.c FUNC [--top K] [--sort S] [--jobs N] [--show N]

regswap.py tries every exchange of two conflicts in the list ConfBefore (0x61a88) returns. This tool tries
more orders of the same list: every "move conflict i to position j" (n*n), plus every permutation of the
first K conflicts (default 6, so 720), each compiled in the emulator and scored with fndiff against the game.

What the answer means:
  - some order gives 0 rows: the source already gives the code generator the game's instructions and only
    the ranking differs - look for a spelling that changes savings or creation order (MATCHING.md,
    "Run regswap on the spelling with the game's control flow");
  - no order gives 0: the text itself has to change (an instruction the game has is not in our IR, e.g. an
    in-place `imul` where the game copies first). Stop sweeping spellings of the same shape.

The conflict count n comes from the first pass (record mode). Writes nothing in src/; work directories under
.work/pi/regorder/. First used 2026-12-10 on left_of 0x1401d (816 orders of the current text, floor 6).
"""
import argparse
import itertools
import os
import struct
import sys
from multiprocessing import Pool

from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import regswap as RS  # noqa: E402
import wccemu  # noqa: E402

B = wccemu.BASE


def compile_order(src, work, fn_index, order, sortk):
    """compile src; in function #fn_index, reorder sort #sortk's list so position p holds old position order[p]"""
    os.makedirs(work, exist_ok=True)
    mod = wccemu.prepare(src, work)
    e = wccemu.WccEmu(work, RS.OPTS + [mod + '.C', '-fo=' + mod + '.OBJ'])
    st = dict(f=0, k=0)

    def done(uc, a, s, _):
        st['f'] += 1
        st['k'] = 0

    def ret(uc, a, s, _):
        if st['f'] == fn_index and st['k'] == sortk and order:
            nodes, p = [], e.r(X.UC_X86_REG_EAX)
            while p:
                nodes.append(p)
                p = e.d32(p)
            nodes = [nodes[i] for i in order]
            for x, y in zip(nodes, nodes[1:] + [0]):
                uc.mem_write(x, struct.pack('<I', y))
            e.w(X.UC_X86_REG_EAX, nodes[0])
        st['k'] += 1

    e.uc.hook_add(UC_HOOK_CODE, done, begin=B + RS.FUNC_DONE, end=B + RS.FUNC_DONE)
    for a in RS.CONF_SORT_CALLS:
        e.uc.hook_add(UC_HOOK_CODE, ret, begin=B + a + 5, end=B + a + 5)
    if e.run():
        raise SystemExit('regorder: compile failed')
    return os.path.join(work, mod + '.OBJ')


def job(args):
    src, work, fn, func, order, sortk = args
    try:
        return RS.rows(compile_order(src, work, fn, order, sortk), func), order
    except SystemExit:
        return 9998, order


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('func')
    ap.add_argument('--top', type=int, default=6)
    ap.add_argument('--sort', type=int, default=0, help='which register sort of the function (0-based)')
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    ap.add_argument('--show', type=int, default=8)
    a = ap.parse_args()
    base = os.path.join(RS.ROOT, '.work', 'pi', 'regorder', a.func)
    fn, _ = RS.function_index(a.src, a.func, os.path.join(base, 'idx'))
    sorts = RS.compile_with(a.src, os.path.join(base, 'rec'), fn, record=True)
    n = len(sorts[a.sort])
    ident = list(range(n))
    orders = set()
    for i in range(n):
        for j in range(n):
            o = ident[:]
            o.insert(j, o.pop(i))
            orders.add(tuple(o))
    for p in itertools.permutations(range(min(a.top, n))):
        orders.add(tuple(list(p) + ident[min(a.top, n):]))
    orders = sorted(orders)
    jobs = [(a.src, os.path.join(base, 'w%d' % k), fn, a.func, list(o), a.sort) for k, o in enumerate(orders)]
    with Pool(a.jobs) as P:
        res = sorted(P.map(job, jobs, chunksize=4))
    print('%s: sort %d has %d conflicts (savings %s); %d orders, best %d rows'
          % (a.func, a.sort, n, sorts[a.sort], len(res), res[0][0]))
    for r, o in res[:a.show]:
        print('%5d  %s' % (r, o))


if __name__ == '__main__':
    main()
