#!/usr/bin/env python3
"""wcperm.py: run decomp-permuter (github.com/simonlindholm/decomp-permuter, MIT) on a near miss, with
wcc386 10.5 in the emulator as its compiler and the game's bytes as its target.

usage:
  wcperm.py setup SRC.c FUNC [--prog rrr] [--alone]
                                              make .work/perm/FUNC[.N]/ (base.c, target.o, compile.sh, settings.toml,
                                              module/SRC.c: a snapshot of the module the candidates are compiled in)
  wcperm.py cc [--module M.c --func F] IN.c -o OUT.obj
                                              (compile.sh) compile one candidate in the emulator: FUNC's text from
                                              IN.c put in place of FUNC in a copy of M.c, or IN.c alone
  wcperm.py objdump --prog P --func F FILE    (objdump_command) list FILE as objdump -d text
  wcperm.py run [--hours H] [--jobs N] SRC.c:FUNC ...
                                              for each function in turn: setup, the permuter for at most H
                                              hours (default 1; it stops earlier on a match), then every
                                              candidate it kept compiled again and counted with fndiff.py

by hand:  .work/venv/bin/python .work/ext-permuter/permuter.py .work/perm/FUNC -j 12 --stop-on-zero --best-only

The permuter's own score (its weights: 5 per register field, 100 per inserted instruction) does not follow
fndiff's row count closely (follower_tick: its best candidate had 36 rows against the base's 9), so `run`
re-counts every output-* candidate and writes the list to rows.txt in the run's directory, best first.

decomp-permuter scores 32-bit x86 ELF objects with GNU objdump. Neither fits here (Watcom writes OMF, and the
target is a function inside RRR.EXE), so this file stands in for both ends:
  - target.o is a bare ELF header (e_machine 3, which is what the permuter reads to pick its x86 rules)
    carrying the program and address; `objdump` lists the game's bytes from .work/le/<prog>.obj1.bin, up to
    the next named function;
  - a candidate is compiled with `#include "rrr.h"` in front (src/rrr.h, Watcom's headers) and listed from its
    OMF object with fixup bytes masked, the same normalisation as fndiff.py (addresses as @).
base.c is the function, rrr.h's extern lines for the globals it uses, the struct definitions they need, and `typedef int T;` stand-ins for the typedef names it uses (pycparser needs
to know them; `cc` drops every top-level typedef line before compiling, so rrr.h's real ones apply).
Registers and stack offsets are compared as text, so slot and register rows both cost.

In place by default (2026-12-06): wcc386 -ox compiles a function differently depending on the functions AFTER
it in the file (camera_follow: 10 rows alone or with rrr.c up to turn_tbl_init, 5 from merge_tbl_init on, 9 with
one trivial function after it; no single later function brings 5), so a candidate scored alone optimises the
wrong target (camera_follow's alone-run finds were 6 alone and 17-33 in rrr.c). A module compile costs 4-6 s
against ~1 s alone (about 5k tries an hour on 12 jobs instead of 21k). --alone restores the old mode."""
import argparse
import json
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wccemu  # noqa: E402

ROOT = wccemu.ROOT
PY = os.path.join(ROOT, '.work/venv/bin/python')
OPTS = ['-bt=dos', '-3r', '-s', '-ox']
MARK = b'WCPERM'


def func_text(src, func):
    m = re.search(r'^[A-Za-z_][^\n;]*\b%s\s*\([^;{]*\)\s*\{' % re.escape(func), src, re.M)
    if not m:
        raise SystemExit('wcperm: %s not found' % func)
    i, depth = m.end(), 1
    while depth:
        depth += {'{': 1, '}': -1}.get(src[i], 0)
        i += 1
    return src[m.start():i]


RRR_H = os.path.join(ROOT, 'src', 'rrr.h')
CLIB_TYPES = {'FILE', 'size_t', 'fpos_t', 'time_t', 'clock_t', 'div_t', 'ldiv_t', 'va_list', 'wchar_t'}
WATCOM_WORDS = re.compile(r'\b(?:__interrupt|__far|__near|__huge|__pascal|__cdecl|__loadds|__saveregs|_Packed|__export)\b\s*')


def decl_texts(src_text=None, func=None):
    """where the declarations come from: rrr.h, and for a module that declares its own globals and types (the
    src/lib/ ones), that module's text before FUNC"""
    texts = [open(RRR_H).read()]
    if src_text is not None and func is not None:
        m = re.search(r'^[A-Za-z_][^\n;]*\b%s\s*\([^;{]*\)\s*\{' % re.escape(func), src_text, re.M)
        texts.append(src_text[:m.start()] if m else src_text)
    return texts


def typedef_names(texts=None):
    names = set(CLIB_TYPES)
    for h in texts or decl_texts():
        names |= set(re.findall(r'typedef\s[^;{]*?\b(\w+)\s*;', h))
        names |= set(re.findall(r'\}\s*(\w+)\s*;', h))
    return names


def externs(idents, texts=None):
    """the plain one-line declarations `[extern|static] TYPE a, b[N], *c [= init];` (rrr.h's, and a module's own
    top-level ones) that declare a name the function uses, as `extern TYPE ...;` lines, so the permuter knows the
    globals' types (it fails on names it cannot type). Only the permuter reads them: cc compiles the module
    (or rrr.h) itself."""
    out = []
    for h in texts or decl_texts():
        for line in h.splitlines():
            if line[:1].isspace():
                continue
            line = WATCOM_WORDS.sub('', line.split('/*')[0].split('//')[0]).strip()
            m = re.match(r'(?:extern\s+|static\s+)?((?:(?:unsigned|signed|short|long|char|int|volatile|const|struct\s+\w+)\s+)+)([^;(){}]+);$', line)
            if not m:
                continue
            parts = [re.split(r'=', n)[0].strip() for n in m.group(2).split(',')]
            names = [re.sub(r'[\s*]|\[.*', '', n) for n in parts]
            if idents & set(names):
                out.append('extern %s%s;' % (m.group(1), ', '.join(parts)))
    return out


STRUCT = re.compile(r'^struct\s+(\w+)\s*\{.*?^\};', re.M | re.S)


def structs(text, texts=None):
    """the `struct T { ... };` definitions (rrr.h's, a module's own) for the struct tags TEXT names, and the tags
    those name, in their order (the permuter needs a struct's fields to type a member access)"""
    h = '\n'.join(texts or decl_texts())
    defs = {m.group(1): m for m in STRUCT.finditer(h)}
    want, todo = set(), set(re.findall(r'\bstruct\s+(\w+)', text))
    while todo:
        t = todo.pop()
        if t in defs and t not in want:
            want.add(t)
            todo |= set(re.findall(r'\bstruct\s+(\w+)', defs[t].group(0)))
    return [re.sub(r'/\*.*?\*/', '', m.group(0), flags=re.S) for t, m in sorted(defs.items(), key=lambda kv: kv[1].start())
            if t in want]


def setup(a):
    src = open(a.src).read()
    alone = getattr(a, 'alone', False)
    body = func_text(src, a.func)
    import objmatch as M
    addr = M.names(a.prog).get(a.func)
    if not addr:
        raise SystemExit('wcperm: %s has no address in %s_names.txt' % (a.func, a.prog))
    d, k = os.path.join(ROOT, '.work', 'perm', a.func), 1
    while os.path.exists(d):            # a new directory per setup: earlier outputs stay where they are
        k += 1
        d = os.path.join(ROOT, '.work', 'perm', '%s.%d' % (a.func, k))
    os.makedirs(d)
    module = None
    if not alone:                       # snapshot: src/ may change while the run goes on
        os.makedirs(os.path.join(d, 'module'))
        module = os.path.join(d, 'module', os.path.basename(a.src))
        shutil.copyfile(a.src, module)
    texts = decl_texts(src, a.func)
    used = set(re.findall(r'\b\w+\b', body)) & typedef_names(texts)
    stubs = ''.join('typedef int %s;\n' % t for t in sorted(used))
    ext = externs(set(re.findall(r'\b\w+\b', body)), texts)
    stubs += ''.join(WATCOM_WORDS.sub('', st) + '\n' for st in structs(body + '\n'.join(ext), texts))
    stubs += ''.join(e + '\n' for e in ext)
    # pycparser does not know Watcom's keywords: base.c goes without them, and cc puts a candidate's body back
    # under the module's own signature
    open(os.path.join(d, 'base.c'), 'w').write(stubs + WATCOM_WORDS.sub('', body) + '\n')
    hdr = bytearray(52)
    hdr[0:4] = b'\x7fELF'
    hdr[4], hdr[5], hdr[6] = 1, 1, 1
    struct.pack_into('<H', hdr, 18, 3)
    open(os.path.join(d, 'target.o'), 'wb').write(bytes(hdr) + MARK + json.dumps(
        dict(prog=a.prog, addr=addr)).encode())
    me = os.path.abspath(__file__)
    extra = '' if alone else ' --module %s --func %s' % (module, a.func)
    open(os.path.join(d, 'compile.sh'), 'w').write('#!/bin/bash\nexec %s %s cc%s "$@"\n' % (PY, me, extra))
    os.chmod(os.path.join(d, 'compile.sh'), 0o755)
    open(os.path.join(d, 'settings.toml'), 'w').write(
        'func_name = "%s"\ncompiler_type = "base"\nobjdump_command = "%s %s objdump --prog %s --func %s"\n'
        % (a.func, PY, me, a.prog, a.func))
    print(d)
    return d


def module_of(d):
    m = os.path.join(d, 'module')
    return os.path.join(m, os.listdir(m)[0]) if os.path.isdir(m) else None


def rows_of(c_file, func, prog, module=None):
    import subprocess
    obj = c_file + '.obj'
    if cc(argparse.Namespace(input=c_file, o=obj, module=module, func=func)):
        return None
    r = subprocess.run([PY, os.path.join(HERE, 'fndiff.py'), prog, obj, func + '_'], capture_output=True, text=True)
    m = re.search(r', (\d+) instruction diffs', r.stdout)
    return int(m.group(1)) if m else None


def run(a):
    import signal
    import subprocess
    permuter = os.path.join(ROOT, '.work', 'ext-permuter', 'permuter.py')
    os.nice(19)                         # lowest priority, inherited by the permuter and every compile: the machine stays usable
    for job in a.jobs_:
        src, func = job.rsplit(':', 1)
        d = setup(argparse.Namespace(src=src, func=func, prog=a.prog, alone=a.alone))
        module = module_of(d)
        base = rows_of(os.path.join(d, 'base.c'), func, a.prog, module)
        print('%s: base %s rows; permuter for at most %g h' % (func, base, a.hours), flush=True)
        with open(d + '.log', 'w') as log:
            p = subprocess.Popen([PY, permuter, d, '-j', str(a.jobs), '--stop-on-zero', '--best-only'],
                                 cwd=os.path.dirname(permuter), stdout=log, stderr=subprocess.STDOUT,
                                 start_new_session=True)
            try:
                p.wait(timeout=a.hours * 3600)
            except subprocess.TimeoutExpired:
                os.killpg(p.pid, signal.SIGINT)         # the permuter's workers are in its process group
                try:
                    p.wait(timeout=60)
                except subprocess.TimeoutExpired:
                    os.killpg(p.pid, signal.SIGKILL)
                    p.wait()
        found = []
        for o in sorted(x for x in os.listdir(d) if x.startswith('output-')):
            n = rows_of(os.path.join(d, o, 'source.c'), func, a.prog, module)
            if n is not None:
                found.append((n, o))
        found.sort(key=lambda t: (t[0], t[1]))
        with open(os.path.join(d, 'rows.txt'), 'w') as f:
            f.write('base %s\n' % base)
            f.writelines('%d %s\n' % t for t in found)
        best = found[0] if found else None
        print('%s: %d candidates; best %s (base %s); %s' % (
            func, len(found), '%d rows, %s' % best if best else '-', base, os.path.join(d, 'rows.txt')), flush=True)


def cc(a):
    text = open(a.input).read()
    work = tempfile.mkdtemp(prefix='wcperm.', dir=os.path.join(ROOT, '.work', 'perm'))
    if getattr(a, 'module', None):
        mod_text = open(a.module).read()
        old, new = func_text(mod_text, a.func), func_text(text, a.func)
        new = old[:old.index('{')] + new[new.index('{'):]      # the body only: the signature stays as written
        path = os.path.join(work, os.path.basename(a.module))
        open(path, 'w').write(mod_text.replace(old, new, 1))
    else:
        text = STRUCT.sub('', text)          # rrr.h defines them; base.c repeats them only for the permuter
        text = '\n'.join(l for l in text.splitlines() if not l.startswith('typedef '))
        path = os.path.join(work, 'p.c')
        open(path, 'w').write('#include "rrr.h"\n' + text + '\n')
    mod = wccemu.prepare(path, work)
    try:
        code = wccemu.WccEmu(work, OPTS + [mod + '.C', '-fo=' + mod + '.OBJ']).run()
    except SystemExit:
        code = 99
    if code:
        sys.stderr.write(wccemu.__name__ + ': compile failed\n')
        return 1
    shutil.copyfile(os.path.join(work, mod + '.OBJ'), a.o)
    shutil.rmtree(work)
    return 0


def listing(a):
    import capstone
    import libmatch as L
    import objmatch as M
    from fndiff import norm
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    data = open(a.file, 'rb').read()
    if data.startswith(b'\x7fELF'):
        meta = json.loads(data[data.index(MARK) + len(MARK):])
        le = json.load(open(os.path.join(ROOT, '.work', 'le', meta['prog'] + '.json')))
        code = open(os.path.join(ROOT, '.work', 'le', meta['prog'] + '.obj1.bin'), 'rb').read()
        cbase = le['objects'][0]['base']
        addr = meta['addr']
        nxt = min((v for v in M.names(meta['prog']).values() if addr < v < cbase + len(code)), default=addr + 0x400)
        buf, vma = code[addr - cbase:nxt - cbase], addr
    else:
        (_, recs), = list(L.modules(data))
        segs = L.code_of(recs)
        pubs = sorted(p for p in M.publics(recs) if p[0] in segs)
        hit = [p for p in pubs if M.plain(p[2]) == a.func]
        if not hit:
            return 1
        seg, off, _ = hit[0]
        end = next((q[1] for q in pubs if q[0] == seg and q[1] > off), len(segs[seg][0]))
        raw, mask = segs[seg]
        buf, vma = bytes(b if not mask[off + k] else 0x90 for k, b in enumerate(raw[off:end])), 0
    out = ['%s:     file format wcperm' % a.file]
    for i in md.disasm(buf, vma):
        t = norm(i.mnemonic + ' ' + i.op_str).split(' ', 1)
        # objdump's layout: "addr:\tmnemonic\targs"; jump targets as offsets from the function start
        args = t[1] if len(t) > 1 else ''
        if i.mnemonic.startswith('j') or i.mnemonic in ('call', 'loop'):
            args = re.sub(r'0x[0-9a-f]+|@', lambda m: m.group(0) if m.group(0) == '@' else hex(int(m.group(0), 16) - vma), args)
        out.append('%8x:\t%s\t%s' % (i.address - vma, t[0], args))
    print('\n'.join(out))
    return 0


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('setup')
    s.add_argument('src')
    s.add_argument('func')
    s.add_argument('--prog', default='rrr')
    s.add_argument('--alone', action='store_true')
    c = sub.add_parser('cc')
    c.add_argument('--module')
    c.add_argument('--func')
    c.add_argument('input')
    c.add_argument('-o', required=True)
    o = sub.add_parser('objdump')
    o.add_argument('--prog', default='rrr')
    o.add_argument('--func', required=True)
    o.add_argument('file')
    r = sub.add_parser('run')
    r.add_argument('jobs_', nargs='+', metavar='SRC.c:FUNC')
    r.add_argument('--hours', type=float, default=1.0)
    r.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    r.add_argument('--prog', default='rrr')
    r.add_argument('--alone', action='store_true')
    a = ap.parse_args()
    if a.cmd == 'setup':
        return setup(a)
    if a.cmd == 'cc':
        return cc(a)
    if a.cmd == 'run':
        return run(a)
    return listing(a)


if __name__ == '__main__':
    sys.exit(main() or 0)
