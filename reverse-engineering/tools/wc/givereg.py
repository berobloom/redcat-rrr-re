#!/usr/bin/env python3
"""givereg.py: show, and force, WHICH register wcc386 10.5 gives each conflict (GiveBestReg), from inside the compiler.

usage: givereg.py SRC.c FUNC [--force K=REG ...] [--try-all] [--jobs N]

regswap.py / regorder.py force the ORDER in which conflicts are allocated (ConfBefore's Shell sort). This tool looks
at the other half of the allocator: once a conflict's turn comes, GiveBestReg picks one of the free registers.
10.5 image offsets (wccemu image, base B), matched to Open Watcom bld/cg/c/regalloc.c:

  GiveRegister 0x61880   called from AssignConflicts 0x61a66 (conf in EAX, needs_one in DL)
  GiveBestReg  0x61508   (conf EAX, tree EDX, except EBX, needs_one CL); recursive for a tree's hi/lo halves
    0x615d0..0x61667     loop over tree->regs (candidate in ESI): skip if it overlaps conf->with.regs ([conf+0x20])
                         or except; TooGreedy 0x613d4 (AL: 0 false, 1 true, 2 maybe) at 0x61607;
                         CountRegMoves 0x61084 at 0x61620 -> EAX = saves; best in EBP, best saves at [esp+8];
                         tie: a register already in GivenRegisters [0x858ac] wins over one that is not
    0x616cc              about to commit: FixInstructions 0x60830 (conf, tree, EBX = EBP = best, 1)
  The LdStAlloc "rover" picker (x86ldstr.c FindRegister 0x6c4bf) never runs under -3r: LdStAlloc 0x6c81c returns
  when the CPU level (word 0x85920 & 0xf) is below 4 (open question 38).

Printed for FUNC: one line per GiveBestReg decision, in allocation order: conflict name, its savings, every
candidate register as REG:saves (g = TooGreedy true, ? = maybe; * = already given in this function), and the
register chosen. --force K=REG makes decision K (the number printed first) commit REG instead; REG must be one the
conflict listed as a non-greedy candidate, else the force is refused. The object is then compared with fndiff.py.
--try-all compiles every alternative of every decision once (one force each, on top of any --force given, so
`--force K=REG --try-all` searches pairs) and lists the rows, best first.
Rest 0 under a force = the C is complete and only that register choice differs (the "oracle" of the
Layered Blind Rewriting paper, MATCHING.md section 9, for the choice rather than the order). Forces change the
decisions after them, so a decision number is only meaningful for the unforced compile's list.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wccemu  # noqa: E402
import wccslots  # noqa: E402
import regswap  # noqa: E402

B = wccemu.BASE
GBR = 0x61508
CAND = 0x615fd           # candidate passed the with/except tests (ESI = reg)
GREED = 0x6160c          # AL = TooGreedy result
SAVES = 0x61625          # EAX = CountRegMoves saves, ESI = reg
COMMIT = 0x616cc         # EBP = chosen register, EDI = conf
RET = 0x61706            # EBX = given (0 = none)
GIVEN = 0x858ac

# hw_reg_set bits of wcc386 10.5 (dword), read off camera_ease_to's parameters (x, y, vx, vy arrive in
# EAX/EDX/EBX/ECX and are homed in EDI/ESI/EBX/ECX) and its byte setcc temps; unknown sets print as hex.
REGS = {0x1000003: 'eax', 0x80000c0: 'edx', 0x200000c: 'ebx', 0x4000030: 'ecx', 0x10000100: 'esi',
        0x20000200: 'edi', 0x400: 'ebp',
        0x3: 'ax', 0xc0: 'dx', 0xc: 'bx', 0x30: 'cx', 0x100: 'si', 0x200: 'di',
        0x2: 'al', 0x1: 'ah', 0x8: 'bl', 0x4: 'bh', 0x20: 'cl', 0x10: 'ch', 0x80: 'dl', 0x40: 'dh'}


def regname(v):
    if v in REGS:
        return REGS[v]
    return '%#x' % v


class GiveProbe(wccslots.Probe):
    def __init__(self, workdir, mod, force, fn):
        super().__init__(workdir, mod)
        self.force = dict(force)
        self.fn = fn
        self.forced = []
        self.stack = []
        for a, f in ((GBR, self._gbr), (CAND, self._cand), (GREED, self._greed), (SAVES, self._saves),
                     (COMMIT, self._commit), (RET, self._ret)):
            self.uc.hook_add(UC_HOOK_CODE, f, begin=B + a, end=B + a)

    def _gbr(self, uc, addr, size, _):
        conf = self.e.r(X.UC_X86_REG_EAX)
        nm = self.d32(conf + 8)
        d = dict(conf=conf, name=self.rec(nm) if nm else None, savings=self.d32(conf + 0x14),
                 tree=self.e.r(X.UC_X86_REG_EDX), cands=[], depth=len(self.stack),
                 given_before=self.d32(B + GIVEN))
        self.cur().setdefault('give', []).append(d)
        self.stack.append(d)

    def _cand(self, uc, addr, size, _):
        self.stack[-1]['cands'].append(dict(reg=self.e.r(X.UC_X86_REG_ESI)))

    def _greed(self, uc, addr, size, _):
        self.stack[-1]['cands'][-1]['greed'] = self.e.r(X.UC_X86_REG_EAX) & 0xff

    def _saves(self, uc, addr, size, _):
        c = self.stack[-1]['cands'][-1]
        c['saves'] = self.e.r(X.UC_X86_REG_EAX)
        if c['saves'] >= 0x80000000:
            c['saves'] -= 1 << 32

    def _commit(self, uc, addr, size, _):
        d = self.stack[-1]
        d['best'] = self.e.r(X.UC_X86_REG_EBP)
        if not self.force or len(self.funcs) - 1 != self.fn:
            return
        k = self.funcs[-1]['give'].index(d)
        lab = k
        if k in self.force:
            want = self.force.pop(k)
            ok = [c['reg'] for c in d['cands'] if c.get('greed') != 1]
            if want not in ok:
                self.forced.append((lab, None, want, ok))
                return
            self.e.w(X.UC_X86_REG_EBP, want)
            d['forced'] = want
            self.forced.append((lab, d['best'], want, ok))

    def _ret(self, uc, addr, size, _):
        d = self.stack.pop()
        d['given'] = self.e.r(X.UC_X86_REG_EBX)



def run(src, fn, force, work):
    os.makedirs(work, exist_ok=True)
    mod = wccemu.prepare(src, work)
    p = GiveProbe(work, mod, force, fn)
    p.run()
    return p, os.path.join(work, mod + '.OBJ')


def rows(obj, func):
    out = subprocess.run([regswap.PY, os.path.join(HERE, 'fndiff.py'), 'rrr', obj, func + '_'],
                         capture_output=True, text=True).stdout
    m = re.search(r', (\d+) instruction diffs', out)
    return (int(m.group(1)) if m else 9999), out


def try_one(args):
    src, fn, func, k, reg, work, base = args
    try:
        p, obj = run(src, fn, base + [(k, reg)], work)
    except SystemExit:
        return 9999, k, reg, 'compile failed'
    note = ''.join('refused' for f in p.forced if f[1] is None)
    return rows(obj, func)[0], k, reg, note


def parse_reg(s):
    inv = {v: k for k, v in REGS.items()}
    if s.lower() in inv:
        return inv[s.lower()]
    return int(s, 0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('func')
    ap.add_argument('--force', action='append', default=[], help='K=REG (REG a name from the table or a hex set)')
    ap.add_argument('--try-all', action='store_true')
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    a = ap.parse_args()
    force = []
    for f in a.force:
        n, r = f.split('=', 1)
        force.append((int(n), parse_reg(r)))
    os.makedirs(os.path.join(wccemu.ROOT, '.work/pi'), exist_ok=True)
    work = tempfile.mkdtemp(prefix='givereg.', dir=os.path.join(wccemu.ROOT, '.work/pi'))
    fn, _ = regswap.function_index(a.src, a.func, os.path.join(work, 'idx'))
    p, obj = run(a.src, fn, force, os.path.join(work, 'p'))
    f = p.funcs[fn]
    for k, d in enumerate(f.get('give', [])):
        lab = p.label(d['name']) if d['name'] else '-'
        cs = []
        for c in d['cands']:
            tag = ''
            if c.get('greed') == 1:
                tag = 'g'
            elif c.get('greed') == 2:
                tag = '?'
            if d['given_before'] & c['reg'] == c['reg']:
                tag += '*'
            cs.append('%s:%s%s' % (regname(c['reg']), c.get('saves', '-'), tag))
        print('%3d %s%-10s sav %-4s -> %-8s %s%s' % (k, '  ' * d['depth'], lab, d['savings'],
                                                 regname(d.get('given', 0)) if d.get('given') else 'MEMORY',
                                                 ' '.join(cs), '  FORCED' if 'forced' in d else ''))
    for lab, was, want, ok in p.forced:
        if was is None:
            print('force %s=%s refused: candidates %s' % (lab, regname(want), ' '.join(regname(o) for o in ok)))
        else:
            print('forced %s: %s -> %s' % (lab, regname(was), regname(want)))
    for lab, want in p.force.items():
        print('force %s=%s: no such conflict reached the commit' % (lab, regname(want)))
    base, out = rows(obj, a.func)
    print('rows:', base)
    if force:
        print(out)
    if a.try_all:
        from multiprocessing import Pool
        jobs = []
        for k, d in enumerate(f.get('give', [])):
            if 'best' not in d or any(k == fk for fk, _ in force):
                continue
            for c in d['cands']:
                if c.get('greed') != 1 and c['reg'] != d['best']:
                    jobs.append((a.src, fn, a.func, k, c['reg'], os.path.join(work, 't%d' % len(jobs)), force))
        print('try-all: %d forces' % len(jobs))
        with Pool(a.jobs) as P:
            res = sorted(P.map(try_one, jobs))
        for r, k, reg, note in res[:25]:
            print('%5s  force %d=%s %s' % (r, k, regname(reg), note))


if __name__ == '__main__':
    main()
