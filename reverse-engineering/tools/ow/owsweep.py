#!/usr/bin/env python3
"""owsweep.py: can ANY register-allocation order of a source shape give the game's bytes? (Open Watcom 2.0 model)

usage: owsweep.py BODIES.py [K]

BODIES.py defines
  SIG     the function's head up to and including the opening brace, e.g. "int f(int a, int b)\\n{\\n"
  GAME    the game's bytes of the function (bytes, e.g. bytes.fromhex('5689c6...'))
  BODIES  [('label', 'body text without the closing brace'), ...]
  PRE     optional text put before SIG (declarations the body needs)

For each body: compile once with the instrumented OW wcc386 (.work/owgit, patch in owgit-instrument.patch) to
read the function's sorted conflict list, then compile once per order of the first K (default 8) conflicts with
non-zero savings after the first (OWORDER/OWORDER_N environment variables, read by the patched SortConflicts),
and compare the code bytes with GAME. Prints, per body, how many orders give the game's bytes exactly.

Valid only where OW 2.0 compiles the function like WCC 10.5/10.6: check that first (compile our current C with
both; for left_of 0x1401d they are byte-identical, for 397 of the 476 matched functions they are not).
A compile is ~5 ms natively, so 8! = 40,320 orders take ~25 s on 8 jobs - about 300x faster than the 10.5
emulator (regorder.py). First used 2026-12-10 on left_of: 29 shapes x 40,320 orders, no exact hit.

Patched compiler switches (the patch): OWDUMPBLK=1 prints the IR before register allocation (DumpBlk), so a
conflict tN can be matched to its instruction; the allocator always prints the sorted conflicts and each
GiveBestReg decision (candidate, TooGreedy, CountRegMoves saves, in-GivenRegisters).
"""
import itertools
import random
import os
import re
import runpy
import subprocess
import sys
from multiprocessing import Pool

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OW = os.path.join(ROOT, '.work', 'owgit')
CC = os.path.join(OW, 'bld/cc/386/linuxx64/binbuild/wcc386.exe')
DIS = os.path.join(OW, 'bld/ndisasm/linux386/wdis.exe')
W = os.path.join(ROOT, '.work', 'pi', 'owsweep')
SAMPLES = 40320


def compile_bytes(src, order, n, k):
    env = dict(os.environ, WATCOM=os.path.join(OW, 'fakeinst'),
               OWORDER=','.join(map(str, order)) if order else '', OWORDER_N=str(n))
    if not order:
        env['OWDUMPBLK'] = '1'   # the IR dump only for the base compile: it slows every compile ~8x
    obj = os.path.join(W, 'o%d.obj' % k)
    r = subprocess.run([CC, '-bt=dos', '-3r', '-s', '-ox', '-fo=' + obj, src], env=env, capture_output=True, text=True)
    out = subprocess.run([DIS, obj], capture_output=True, text=True).stdout
    hx = ''.join(l[6:].split('\t')[0].replace(' ', '') for l in out.split('\n')
                 if re.match(r'^[0-9A-F]{4}  [0-9A-F]', l))
    return bytes.fromhex(hx), r.stdout


def job(a):
    src, order, n, k, game = a
    return compile_bytes(src, order, n, k)[0] == game, order


def sweep(name, text, game, k_max):
    src = os.path.join(W, name + '.c')
    open(src, 'w').write(text)
    code, dump = compile_bytes(src, None, 0, 10 ** 8)
    sect = dump.split('REGALLOC sorted conflicts:')[1].split('REGALLOC givebest')[0]
    names = re.findall(r'^[0-9A-F]+ (\S+) id ', sect, re.M)
    sav = [int(x) for x in re.findall(r'Savings (\d+)', sect)]
    n = len(names)
    starts = [int(x) for x in re.findall(r'Instruction (\d+) to Instruction', sect)]
    ir = dump.split('REGALLOC instructions:')[1].split('REGALLOC sorted')[0] if 'REGALLOC instructions:' in dump else ''
    ifs = [int(x) for x in re.findall(r'\(\s*(\d+)\):\s+if ', ir)]
    tail = min(ifs) if ifs else 10 ** 9
    # every conflict that can get a register, except the ones born at or after the first compare
    # (the return's setg/movzx chain), which only follow the others
    cand = [i for i in range(n) if sav[i] > 0 and starts[i] < tail]
    rest = [i for i in range(n) if i not in cand]
    if len(cand) <= k_max:
        orders = [list(p) + rest for p in itertools.permutations(cand)]
        how = 'all'
    else:
        # 2026-12-10: never truncate the candidate list - de3's x product was the 9th candidate and
        # had to precede x1, so a truncated list reported 0 hits for a shape with 27,489 of 362,880.
        # Sample full orders instead (hits are a few percent of orders when a shape works at all).
        rng = random.Random(1)
        seen = set()
        while len(seen) < SAMPLES:
            p = cand[:]
            rng.shuffle(p)
            seen.add(tuple(p))
        orders = [list(p) + rest for p in sorted(seen)]
        how = 'sampled'
    with Pool(8) as P:
        res = P.map(job, [(src, o, n, k, game) for k, o in enumerate(orders)], chunksize=32)
    hits = [o for m, o in res if m]
    print('%-16s conflicts=%-3d cand=%-3d orders=%-6d (%s) exact=%-5d unforced=%s %s' % (
        name, n, len(cand), len(orders), how, len(hits), 'EXACT' if code == game else '-',
        ' '.join(names[i] for i in hits[0]) if hits else ''), flush=True)


def main():
    os.makedirs(W, exist_ok=True)
    cfg = runpy.run_path(sys.argv[1])
    k_max = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    for name, body in cfg['BODIES']:
        sweep(name, cfg.get('PRE', '') + cfg['SIG'] + body + '}\n', cfg['GAME'], k_max)


if __name__ == '__main__':
    main()
