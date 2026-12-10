#!/usr/bin/env python3
"""ownatural.py: compile many spellings in the instrumented OW 2.0 and print, per spelling, whether its
natural (unforced) code equals the game's bytes, and its register ranking (conflict:savings, sorted).

usage: ownatural.py BODIES.py        (same BODIES.py format as owsweep.py: SIG, GAME, BODIES, optional PRE)

A compile is a few ms, so hundreds of spellings take seconds. Use it after owsweep.py has shown which
allocation order a shape needs: the ranking printed here shows which spellings give the conflicts the
savings that order needs. Confirm every EXACT in 10.5 (tools/wc/vbatch.py, in module) before keeping it -
OW 2.0 matches 10.5 only for some functions. First used 2026-12-10: 480 variable-reuse shapes of left_of
0x1401d in 3 s, 8 EXACT, all 8 MATCH in 10.5.
"""
import os
import re
import runpy
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import owsweep as O  # noqa: E402


def main():
    cfg = runpy.run_path(sys.argv[1])
    os.makedirs(O.W, exist_ok=True)
    for k, (name, body) in enumerate(cfg['BODIES']):
        src = os.path.join(O.W, 'nat_%s.c' % name)
        open(src, 'w').write(cfg.get('PRE', '') + cfg['SIG'] + body + '}\n')
        code, dump = O.compile_bytes(src, None, 0, 500000 + k)
        if 'REGALLOC sorted conflicts:' not in dump:
            print('%-16s compile error' % name)
            continue
        sect = dump.split('REGALLOC sorted conflicts:')[1].split('REGALLOC givebest')[0]
        ranking = re.findall(r'^[0-9A-F]+ (\S+) id .*?Savings (\d+)', sect, re.S | re.M)
        print('%-16s %s  %s' % (name, 'EXACT' if code == cfg['GAME'] else '-    ',
                                ' '.join('%s:%s' % (a, b) for a, b in ranking if b != '0')))


if __name__ == '__main__':
    main()
