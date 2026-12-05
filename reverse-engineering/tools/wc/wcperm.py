#!/usr/bin/env python3
"""wcperm.py: run decomp-permuter (github.com/simonlindholm/decomp-permuter, MIT) on a near miss, with
wcc386 10.5 in the emulator as its compiler and the game's bytes as its target.

usage:
  wcperm.py setup SRC.c FUNC [--prog rrr]     make .work/perm/FUNC[.N]/ (base.c, target.o, compile.sh, settings.toml)
  wcperm.py cc IN.c -o OUT.obj                (compile.sh) compile one candidate in the emulator
  wcperm.py objdump --prog P --func F FILE    (objdump_command) list FILE as objdump -d text

then:  .work/venv/bin/python .work/ext-permuter/permuter.py .work/perm/FUNC -j 12

decomp-permuter scores 32-bit x86 ELF objects with GNU objdump. Neither fits here (Watcom writes OMF, and the
target is a function inside RRR.EXE), so this file stands in for both ends:
  - target.o is a bare ELF header (e_machine 3, which is what the permuter reads to pick its x86 rules)
    carrying the program and address; `objdump` lists the game's bytes from .work/le/<prog>.obj1.bin, up to
    the next named function;
  - a candidate is compiled with `#include "rrr.h"` in front (src/rrr.h, Watcom's headers) and listed from its
    OMF object with fixup bytes masked, the same normalisation as fndiff.py (addresses as @).
base.c is the function, rrr.h's extern lines for the globals it uses, the struct definitions they need, and `typedef int T;` stand-ins for the typedef names it uses (pycparser needs
to know them; `cc` drops every top-level typedef line before compiling, so rrr.h's real ones apply).
Registers and stack offsets are compared as text, so slot and register rows both cost."""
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


def typedef_names():
    h = open(os.path.join(ROOT, 'src', 'rrr.h')).read()
    names = set(re.findall(r'typedef\s[^;{]*?\b(\w+)\s*;', h))
    names |= set(re.findall(r'\}\s*(\w+)\s*;', h))
    return names


def externs(idents):
    """rrr.h's plain one-line `extern TYPE a, b[N], *c;` statements that declare a name the function uses,
    so the permuter knows the globals' types (it fails on names it cannot type). rrr.h is included again when
    a candidate is compiled; the repeated declarations are the same, which C allows."""
    out = []
    for line in open(os.path.join(ROOT, 'src', 'rrr.h')):
        line = line.split('/*')[0].split('//')[0].strip()
        m = re.match(r'extern\s+((?:(?:unsigned|signed|short|long|char|int|struct\s+\w+)\s+)+)([^;()]+);$', line)
        if not m:
            continue
        names = [re.sub(r'[\s*]|\[.*', '', n) for n in m.group(2).split(',')]
        if idents & set(names):
            out.append(line)
    return out


STRUCT = re.compile(r'^struct\s+(\w+)\s*\{.*?^\};', re.M | re.S)


def structs(text):
    """rrr.h's `struct T { ... };` definitions for the struct tags TEXT names, and the tags those name, in
    rrr.h's order (the permuter needs a struct's fields to type a member access)"""
    h = open(os.path.join(ROOT, 'src', 'rrr.h')).read()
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
    used = set(re.findall(r'\b\w+\b', body)) & typedef_names()
    stubs = ''.join('typedef int %s;\n' % t for t in sorted(used))
    ext = externs(set(re.findall(r'\b\w+\b', body)))
    stubs += ''.join(st + '\n' for st in structs(body + '\n'.join(ext)))
    stubs += ''.join(e + '\n' for e in ext)
    open(os.path.join(d, 'base.c'), 'w').write(stubs + body + '\n')
    hdr = bytearray(52)
    hdr[0:4] = b'\x7fELF'
    hdr[4], hdr[5], hdr[6] = 1, 1, 1
    struct.pack_into('<H', hdr, 18, 3)
    open(os.path.join(d, 'target.o'), 'wb').write(bytes(hdr) + MARK + json.dumps(
        dict(prog=a.prog, addr=addr)).encode())
    me = os.path.abspath(__file__)
    open(os.path.join(d, 'compile.sh'), 'w').write('#!/bin/bash\nexec %s %s cc "$@"\n' % (PY, me))
    os.chmod(os.path.join(d, 'compile.sh'), 0o755)
    open(os.path.join(d, 'settings.toml'), 'w').write(
        'func_name = "%s"\ncompiler_type = "base"\nobjdump_command = "%s %s objdump --prog %s --func %s"\n'
        % (a.func, PY, me, a.prog, a.func))
    print(d)


def cc(a):
    text = open(a.input).read()
    text = STRUCT.sub('', text)          # rrr.h defines them; base.c repeats them only for the permuter
    text = '\n'.join(l for l in text.splitlines() if not l.startswith('typedef '))
    work = tempfile.mkdtemp(prefix='wcperm.', dir=os.path.join(ROOT, '.work', 'perm'))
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
    c = sub.add_parser('cc')
    c.add_argument('input')
    c.add_argument('-o', required=True)
    o = sub.add_parser('objdump')
    o.add_argument('--prog', default='rrr')
    o.add_argument('--func', required=True)
    o.add_argument('file')
    a = ap.parse_args()
    if a.cmd == 'setup':
        return setup(a)
    if a.cmd == 'cc':
        return cc(a)
    return listing(a)


if __name__ == '__main__':
    sys.exit(main() or 0)
