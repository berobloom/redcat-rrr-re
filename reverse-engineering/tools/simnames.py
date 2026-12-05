#!/usr/bin/env python3
"""simnames.py: name candidates for RRR's own C (0x10010-0x1B915) from the sibling programs' debug info.

For every RRR function (rrr_names.txt starts) and every function of the game modules (\\PROG\\ paths
and .asm, not C:\\PROTMOD) of REKEN.EXE, RKLEUR.EXE and topo.exe (wdbg.py), scores mnemonic-sequence
similarity (difflib), string-literal overlap and callee-name overlap, and prints the best candidate.
usage: simnames.py > out.txt   (needs .work/le/{rrr,reken,rkleur,topo}; research/discoveries.md
"Sibling Davilex titles")
"""
import sys, re, difflib, collections, subprocess, json
sys.path.insert(0, 'reverse-engineering/tools')
from lelib import Image
import capstone
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
SIB = {'reken': '.work/iso/REKEN.EXE', 'rkleur': '.work/extra/kleurboek/RKLEUR.EXE', 'topo': '.work/extra/stedentocht/topo.exe'}
plain = lambda n: (n[:-1] if n.endswith('_') else n[1:] if n.startswith('_') else n)
low = lambda n: plain(n).strip('_').lower()
def rrr_names():
    d = {}
    for l in open('reverse-engineering/analysis/rrr_names.txt'):
        m = re.match(r'(0x[0-9a-f]+)\s+(\S+)', l)
        if m: d.setdefault(int(m.group(1), 16), m.group(2))
    return d
def sib(tag):
    m = json.load(open('.work/le/%s.json' % tag)); bases = [o['base'] for o in m['objects']]
    out = subprocess.run(['.work/venv/bin/python', 'reverse-engineering/tools/wdbg.py', SIB[tag], 'all'], capture_output=True, text=True).stdout
    names, game = {}, []
    for l in out.splitlines():
        f = l.split('\t')
        if f[0] == 'gbl':
            seg, off = f[1].split(':'); names[bases[int(seg) - 1] + int(off, 16)] = (plain(f[4]), f[3].split('\\')[-1])
        elif f[0] == 'addr' and f[1].startswith('1:') and re.search(r'\\prog\\|\.asm$', f[4], re.I) and 'PROTMOD' not in f[4]:
            a = bases[0] + int(f[1][2:], 16); game.append((a, a + int(f[2], 16), f[4].split('\\')[-1]))
    return names, game
def feats(img, names, a, e):
    mn, strs, calls = [], set(), collections.Counter()
    for i in md.disasm(img.read(a, e - a), a):
        mn.append(i.mnemonic)
        for v in re.findall(r'0x[0-9a-f]{5,}', i.op_str):
            v = int(v, 16)
            if i.mnemonic in ('call', 'jmp') and v in names:
                n = names[v]; calls[low(n[0] if isinstance(n, tuple) else n)] += 1
            elif not img.is_code(v):
                s = img.cstr(v)
                if s and len(s) >= 3 and s.isprintable(): strs.add(s)
    return mn, strs, calls
J = lambda a, b: len(a & b) / len(a | b) if a | b else None
def score(fa, fb):
    (ma, sa, ca), (mb, sb, cb) = fa, fb
    sj = J(sa, sb); cj = J(set(ca), set(cb))
    sm = difflib.SequenceMatcher(None, ma, mb, autojunk=False).ratio()
    parts = [(sm, 1.0)] + ([(sj, 2.0)] if sj is not None else []) + ([(cj, 1.0)] if cj is not None else [])
    return sum(v * w for v, w in parts) / sum(w for _, w in parts), sm, sj, cj
R = Image('rrr'); rn = rrr_names()
starts = sorted(a for a in rn if 0x10010 <= a < 0x1b916)
rfun = [(a, starts[i + 1] if i + 1 < len(starts) else 0x1b916) for i, a in enumerate(starts)]
rfe = {a: feats(R, rn, a, e) for a, e in rfun}
cands = []
for tag in SIB:
    img = Image(tag); names, game = sib(tag)
    fs = sorted(a for a in names if any(s <= a < e for s, e, _ in game))
    for i, a in enumerate(fs):
        e = min([x for x in fs if x > a] + [g[1] for g in game if g[0] <= a < g[1]])
        if e - a < 8: continue
        cands.append((tag, a, e, names[a][0], names[a][1], feats(img, names, a, e)))
print('candidates', len(cands), file=sys.stderr)
res = []
for a, e in rfun:
    fa = rfe[a]
    if len(fa[0]) < 6: continue
    best = sorted(((score(fa, c[5]),) + c[:5] for c in cands if 0.4 < len(c[5][0]) / len(fa[0]) < 2.5), key=lambda t: -t[0][0])[:2]
    res.append((a, rn[a], e - a, best))
for a, n, sz, best in res:
    if not best: continue
    (s, sm, sj, cj), tag, ca, ce, cn, cm = best[0]
    second = best[1][0][0] if len(best) > 1 else 0
    f = lambda x: '-' if x is None else '%.2f' % x
    print('0x%x %-26s %5d  %.2f (seq %s str %s call %s) %-7s %-30s %-12s %5d  2nd %.2f' % (a, n, sz, s, f(sm), f(sj), f(cj), tag, cn, cm, ce - ca, second))
