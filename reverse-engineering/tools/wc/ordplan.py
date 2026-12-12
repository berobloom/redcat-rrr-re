"""ordplan.py: which edits of a function's conflict list would make it match? (wcc386 10.5, register sort 0)

usage: ordplan.py SRC.c FUNC WORKDIR [JOBS] [GOOD.txt]

Records the unsorted conflict list before register sort 0 of FUNC, checks that a Python copy of the compiler's
unstable Shell sort (savings descending) gives the compiler's own order, then for every edit of the list -
rm_X (one temp fewer), insQ_sS (one more conflict with savings S at raw place Q), sav_X+-d - computes the order
the model gives and FORCES that order in the real compiler (the list SortList returns is relinked), scoring with
fndiff. A 0 says the edit is enough if the source can make it. With GOOD.txt (edit tags, e.g. the singles that
scored best) it tries pairs: each good edit with each other good edit, removal and insertion.
Forcing only reorders the existing conflicts; a removed one keeps its place, an inserted one is not there.
Work dirs under WORKDIR; nothing in src/. (Layered Blind Rewriting's "force target order, then dose-then-place".)"""
import sys, os, struct, subprocess, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from multiprocessing import Pool
from unicorn import UC_HOOK_CODE
from unicorn import x86_const as X
import wccemu, wccslots, regswap
B = wccemu.BASE

def shell(a, before):
    a = list(a); n = len(a); gap = n; adjust = 1
    while True:
        adjust = 1 - adjust; gap = gap // 2 + adjust
        while True:
            sw = False
            for i in range(n - gap):
                if before(a[i + gap], a[i]): a[i], a[i + gap] = a[i + gap], a[i]; sw = True
            if not sw: break
        if gap == 1: break
    return a

class P(wccslots.Probe):
    def __init__(self, w, mod, fn, order=None):
        super().__init__(w, mod); self.fn = fn; self.order = order; self.fidx = -1; self.nsort = 0
        self.raw = None; self.got = None
        for a in regswap.CONF_SORT_CALLS:
            self.uc.hook_add(UC_HOOK_CODE, self._pre, begin=B + a, end=B + a)
            self.uc.hook_add(UC_HOOK_CODE, self._post, begin=B + a + 5, end=B + a + 5)
    def _mine(self):
        fi = len(self.funcs) - 1 if self.funcs and not self.funcs[-1].get('done') else len(self.funcs)
        return fi
    def _pre(self, uc, a, s, _):
        fi = self._mine()
        if fi != self.fidx: self.fidx, self.nsort = fi, 0
        else: self.nsort += 1
        if fi != self.fn or self.nsort != 0: return
        p = self.e.r(X.UC_X86_REG_EAX); raw = []
        while p:
            nm = self.d32(p + 8); raw.append((p, self.label(self.rec(nm)) if nm else '-', self.d32(p + 0x14))); p = self.d32(p)
        self.raw = raw
    def _post(self, uc, a, s, _):
        if self._mine() != self.fn or self.nsort != 0 or self.got is not None: return
        p = self.e.r(X.UC_X86_REG_EAX); got = []
        while p: got.append(p); p = self.d32(p)
        self.got = got
        if self.order is not None:
            nodes = [self.raw[i][0] for i in self.order]
            for x, y in zip(nodes, nodes[1:] + [0]): uc.mem_write(x, struct.pack('<I', y))
            self.e.w(X.UC_X86_REG_EAX, nodes[0])

def rows(obj, func):
    out = subprocess.run([regswap.PY, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fndiff.py'), 'rrr', obj, func + '_'], capture_output=True, text=True).stdout
    m = re.search(r', (\d+) instruction diffs', out); return int(m.group(1)) if m else 9999

SRC = FUNC = FN = WORK = None
def run(args):
    tag, order = args
    w = '%s/%s' % (WORK, tag); os.makedirs(w, exist_ok=True)
    mod = wccemu.prepare(SRC, w); p = P(w, mod, FN, order)
    try:
        p.run()
    except SystemExit:          # a forced order can crash the compiler; a dead pool worker hangs Pool.map forever
        return 9999, tag, None
    r = rows(os.path.join(w, mod + ".OBJ"), FUNC)
    return (r, tag, p) if order is None else (r, tag, None)

def model(items):  # items: list of (rawindex or None, savings) ; returns order of raw indices
    s = shell(items, lambda x, y: x[1] > y[1])
    return [i for i, _ in s if i is not None]

if __name__ == '__main__':
    SRC, FUNC = sys.argv[1], sys.argv[2]
    WORK = sys.argv[3]; os.makedirs(WORK, exist_ok=True)
    FN, _ = regswap.function_index(SRC, FUNC, WORK + '/idx')
    r0, _, p0 = run(('base', None))
    raw = p0.raw; pos = {n: i for i, (n, _, _) in enumerate(raw)}
    actual = [pos[n] for n in p0.got]
    base = [(i, s) for i, (_, _, s) in enumerate(raw)]
    m = model(base)
    print('base rows', r0, 'conflicts', len(raw), 'model==compiler:', m == actual)
    if m != actual: raise SystemExit('model mismatch')
    lab = [l for _, l, _ in raw]
    # edits as list transforms on [(rawidx|None, savings)]; removal/insertion keyed by raw index so they compose
    E = []
    for k in range(len(raw)):
        E.append(('rm_%s' % lab[k], lambda L, k=k: [x for x in L if x[0] != k]))
        for d in (-1, 1, 2):
            if base[k][1] + d >= 0:
                E.append(('sav_%s%+d' % (lab[k], d), lambda L, k=k, d=d: [(i, s + d) if i == k else (i, s) for i, s in L]))
    svals = sorted(set(s for _, s in base) | {0, 1})
    for q in range(len(raw) + 1):
        for sv in svals:
            def ins(L, q=q, sv=sv):
                out = []; done = False
                for x in L:
                    if not done and x[0] is not None and x[0] >= q: out.append((None, sv)); done = True
                    out.append(x)
                if not done: out.append((None, sv))
                return out
            E.append(('ins%d_s%d' % (q, sv), ins))
    good = set(open(sys.argv[5]).read().split()) if len(sys.argv) > 5 else None
    edits = []
    if good is None:
        for tag, f in E: edits.append((tag, model(f(base))))
    else:
        G = [(t, f) for t, f in E if t in good]
        for a in range(len(G)):
            for t2, f2 in E:
                if not (t2 in good or t2.startswith(('rm_', 'ins'))): continue
                if t2 == G[a][0] or (t2 in good and E.index((t2, f2)) < E.index(G[a])): continue
                edits.append(('%s+%s' % (G[a][0], t2), model(f2(G[a][1](base)))))
    # dedupe by order; removed item keeps the place it had (append at its sorted place in base) - for rm, put it back where the
    # model would leave a dummy-free list: we only force the remaining order and append removed item at its base position
    seen = {}; jobs = []
    for tag, order in edits:
        if len(order) < len(raw):
            miss = [i for i in actual if i not in order][0]
            j = actual.index(miss); order = order[:j] + [miss] + order[j:]
        key = tuple(order)
        if key == tuple(actual): continue
        if key in seen: seen[key].append(tag); continue
        seen[key] = [tag]; jobs.append(('j%d' % len(jobs), list(order)))
    print('edits', len(edits), 'distinct new orders', len(jobs))
    keys = list(seen)
    with Pool(int(sys.argv[4]) if len(sys.argv) > 4 else 10) as Pl:
        res = Pl.map(run, jobs)
    res = sorted((r, int(t[1:])) for r, t, _ in res)
    from collections import Counter
    print('rows:', dict(sorted(Counter(r for r, _ in res).items())))
    for r, j in res[:int(os.environ.get('ORDPLAN_TOP', '25'))]:
        print(r, ' '.join(seen[keys[j]])[:300])
