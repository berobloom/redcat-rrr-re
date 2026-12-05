#!/usr/bin/env python3
"""pairswap.py: try every in-place swap of two same-type local declarations of a near miss.

usage: pairswap.py SRC.c FUNC [--rounds N] [--jobs N]

Why: WCC breaks ties between equal use counts (stack slots) and equal savings (registers) by list order, and both
lists follow declaration order (tools/wc/wccslots.py). Moving one declaration shifts every name between its old
and new place, so it reshuffles whole ties; swapping two names in place exchanges only their two places in each
tie. hit_test 0x1430e went from 5 rows to MATCH that way after ~9,300 move-style declaration orders had not.

The function's declarations are the `TYPE a, b, c;` statements at the top of its body (initialisers, arrays and
pointers stay where they are). Every pair of names with the same declared type is swapped in its declaration
statements only, each variant compiled in the emulator (wccemu.py, -bt=dos -3r -s -ox) and scored with fndiff
against the game. With --rounds N > 1 the best variant becomes the base of the next round (a greedy walk).
Prints the variants that beat the base, best first. Writes nothing in src/."""
import argparse
import itertools
import os
import re
import subprocess
import sys
import tempfile
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wccemu  # noqa: E402

ROOT = wccemu.ROOT
PY = os.path.join(ROOT, '.work/venv/bin/python')
OPTS = ['-bt=dos', '-3r', '-s', '-ox']


def func_span(src, func):
    m = re.search(r'^[A-Za-z_][^\n;]*\b%s\s*\([^;{]*\)\s*\{' % re.escape(func), src, re.M)
    if not m:
        raise SystemExit('pairswap: %s not found' % func)
    i, depth = m.end(), 1
    while depth:
        depth += {'{': 1, '}': -1}.get(src[i], 0)
        i += 1
    return m.end(), i


DECL = re.compile(r'^(\s*)((?:register\s+|unsigned\s+|signed\s+|short\s+|long\s+|char\s+|int\s+|struct\s+\w+\s+|\w+_t\s+)+)'
                  r'([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*)\s*;\s*$')


def declarations(src, func):
    """[(start, end, type, [names])] of the plain declaration statements at the top of FUNC's body"""
    b, e = func_span(src, func)
    out, pos = [], b
    for line in src[b:e].splitlines(True):
        s = line.strip()
        if not s or s.startswith('/*') or s.startswith('*') or s.startswith('//'):
            pos += len(line)
            continue
        m = DECL.match(line.rstrip('\n'))
        if m:
            names = [n.strip() for n in m.group(3).split(',')]
            out.append((pos, pos + len(line), ' '.join(m.group(2).split()), names, m.group(1)))
            pos += len(line)
            continue
        if re.match(r'\s*[A-Za-z_][\w\s\*]*[\s\*]\w+\s*(\[[^\]]*\])?\s*(=[^;]*)?;', line) and '(' not in line.split('=')[0]:
            pos += len(line)        # another declaration (pointer, array, initialiser): kept as is
            continue
        break
    return out


def swap_variant(src, decls, a, b):
    """src with names a and b exchanged in the declaration statements only"""
    out, last = [], 0
    for start, end, ty, names, indent in decls:
        new = [b if n == a else a if n == b else n for n in names]
        out.append(src[last:start])
        out.append('%s%s %s;\n' % (indent, ty, ', '.join(new)))
        last = end
    out.append(src[last:])
    return ''.join(out)


def score(job):
    text, func, tag, work = job
    d = os.path.join(work, tag)
    os.makedirs(d, exist_ok=True)
    path = os.path.join(d, 'm.c')
    open(path, 'w').write(text)
    mod = wccemu.prepare(path, d)
    try:
        code = wccemu.WccEmu(d, OPTS + [mod + '.C', '-fo=' + mod + '.OBJ']).run()
    except SystemExit:
        return 9999, tag
    if code:
        return 9998, tag
    r = subprocess.run([PY, os.path.join(HERE, 'fndiff.py'), 'rrr', os.path.join(d, mod + '.OBJ'), func + '_'],
                       capture_output=True, text=True).stdout.strip().splitlines()
    m = re.search(r', (\d+) instruction diffs', r[-1] if r else '')
    return (int(m.group(1)) if m else 9997), tag


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('func')
    ap.add_argument('--rounds', type=int, default=1)
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    a = ap.parse_args()
    src = open(a.src).read()
    os.makedirs(os.path.join(ROOT, '.work/pi'), exist_ok=True)
    work = tempfile.mkdtemp(prefix='pairswap.', dir=os.path.join(ROOT, '.work/pi'))
    base_rows, _ = score((src, a.func, 'base', work))
    print('%s: base %d rows' % (a.func, base_rows))
    history = []
    for rnd in range(a.rounds):
        decls = declarations(src, a.func)
        bytype = {}
        for _, _, ty, names, _ in decls:
            bytype.setdefault(ty.replace('register ', ''), []).extend(names)
        pairs = [(x, y) for ns in bytype.values() for x, y in itertools.combinations(ns, 2)]
        if not pairs:
            print('no same-type pairs in the declarations')
            return
        jobs = [(swap_variant(src, decls, x, y), a.func, 'r%d_%s_%s' % (rnd, x, y), work) for x, y in pairs]
        with Pool(a.jobs) as p:
            res = sorted(p.map(score, jobs))
        better = [(n, t) for n, t in res if n < base_rows]
        print('round %d: %d swaps, %d better than %d' % (rnd + 1, len(pairs), len(better), base_rows))
        for n, t in better[:15]:
            print('  %4d  %s' % (n, t.split('_', 1)[1].replace('_', ' <-> ')))
        if not better:
            break
        n, t = better[0]
        x, y = t.split('_', 1)[1].split('_')
        src = swap_variant(src, decls, x, y)
        history.append((x, y, n))
        base_rows = n
        if n == 0:
            break
    if history:
        print('walk:', ', '.join('%s<->%s (%d)' % h for h in history))
        out = os.path.join(work, 'best.c')
        open(out, 'w').write(src)
        print('best source:', out)


if __name__ == '__main__':
    main()
