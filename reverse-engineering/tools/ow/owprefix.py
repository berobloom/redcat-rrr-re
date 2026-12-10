#!/usr/bin/env python3
"""owprefix.py: which spellings CAN give a piece of the game's code under some register order?

usage: owprefix.py BODIES.py FUNC REGEX [--samples S] [--upto HEX]

BODIES.py defines BODIES = [(name, text), ...]: whole function texts (a module's `#include "rrr.h"` is put in
front; rrr.h must sit next to the compiled files, in W below). Each body is compiled once in the instrumented
OW 2.0 (tools/ow/owgit-instrument.patch) to count its conflicts, then under S random full orders (OWORDER),
and the orders whose FUNC bytes (hex, fixups 00) match REGEX are counted. --upto cuts the bytes at the first
occurrence of HEX (e.g. e800000000, the first call) so REGEX only has to describe a head.

Use it when regswap/regorder say a row is NOT an order of the current text: the text has to change, and this
finds which texts allow the game's instructions at all, in milliseconds a compile. OW 2.0 differs from 10.5
for most functions, so only use it on a piece of code OW reproduces (check the control first), and confirm
every hit in 10.5 (tools/wc/vbatch.py, regswap.py). First used 2026-12-10 on follower_tick 0x167aa's head
(1350 generated shapes; 405 give `cwde; mov esi,eax; dec eax; shl esi,4` before the call - all of them a
dead store of n << 4 into a variable reassigned before the objects use).
"""
import argparse
import os
import random
import re
import runpy
import subprocess
from multiprocessing import Pool

R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
OW = os.path.join(R, '.work/owgit')
CC = os.path.join(OW, 'bld/cc/386/linuxx64/binbuild/wcc386.exe')
DIS = os.path.join(OW, 'bld/ndisasm/linux386/wdis.exe')
W = os.path.join(R, '.work/pi/owprefix')


def compile_hex(src, func, order, n, k, dump=False):
    env = dict(os.environ, WATCOM=os.path.join(OW, 'fakeinst'),
               OWORDER=','.join(map(str, order)) if order else '', OWORDER_N=str(n))
    if dump:
        env['OWDUMPBLK'] = '1'
    obj = os.path.join(W, 'o%d.obj' % k)
    r = subprocess.run([CC, '-bt=dos', '-3r', '-s', '-ox', '-i=' + os.path.join(OW, 'bld/hdr/dos/h'),
                        '-fo=' + obj, src], env=env, capture_output=True, text=True, cwd=W)
    out = subprocess.run([DIS, obj], capture_output=True, text=True).stdout
    out = out.split(func + '_:')[1] if func + '_:' in out else ''
    out = re.split(r'\n\S+_:', out)[0]
    hx = ''.join(l[6:].split('\t')[0].replace(' ', '') for l in out.split('\n')
                 if re.match(r'^[0-9A-F]{4}  [0-9A-F]', l))
    return hx.lower(), r.stdout


def one(a):
    k, name, body, func, pat, upto, samples = a
    src = os.path.join(W, 'b%d.c' % k)
    open(src, 'w').write('#include "rrr.h"\n' + body)
    _, dump = compile_hex(src, func, None, 0, k, dump=True)
    if 'REGALLOC sorted conflicts:' not in dump:
        return name, -1, 0, ''
    sect = dump.split('REGALLOC sorted conflicts:')[1].split('REGALLOC givebest')[0]
    n = len(re.findall(r'^[0-9A-F]+ (\S+) id ', sect, re.M))
    rng = random.Random(k)
    hits, example = 0, ''
    for _ in range(samples):
        o = list(range(n))
        rng.shuffle(o)
        hx = compile_hex(src, func, o, n, k)[0]
        if upto and upto in hx:
            hx = hx[:hx.find(upto)]
        if re.search(pat, hx):
            hits += 1
            example = hx
    return name, n, hits, example


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bodies')
    ap.add_argument('func')
    ap.add_argument('regex')
    ap.add_argument('--samples', type=int, default=200)
    ap.add_argument('--upto', default='')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    a = ap.parse_args()
    os.makedirs(W, exist_ok=True)
    hdr = os.path.join(W, 'rrr.h')
    open(hdr, 'w').write(open(os.path.join(R, 'src/rrr.h')).read())
    bodies = runpy.run_path(a.bodies)['BODIES']
    print('%d shapes, %d orders each' % (len(bodies), a.samples), flush=True)
    jobs = [(k, nm, b, a.func, a.regex, a.upto.lower(), a.samples) for k, (nm, b) in enumerate(bodies)]
    with Pool(a.jobs) as P:
        for name, n, hits, ex in P.imap_unordered(one, jobs):
            if n < 0:
                print('ERR %s' % name, flush=True)
            elif hits:
                print('HIT %-40s n=%d hits=%d/%d %s' % (name, n, hits, a.samples, ex[:80]), flush=True)
    print('done', flush=True)


if __name__ == '__main__':
    main()
