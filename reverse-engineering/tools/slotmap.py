"""slotmap.py RRR:REKEN:LEN ...: for each pair (RRR address, REKEN address, length), align a RRR function with REKEN's copy instruction by
instruction and print each differing 32-bit operand: RRR value -> REKEN symbol+off (wdbg globals)."""
import bisect, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone, wdbg
from lelib import Image
_, _, secs = wdbg.decode(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '.work', 'iso', 'REKEN.EXE'))
syms = []
for sec_id, mods, gbls, addrs in secs:
    for seg, off, mod, kind, name in gbls:
        syms.append(((0x10000 if seg == 1 else 0x40000) + off, name))
syms.sort(); keys = [a for a, _ in syms]
def sym(v):
    i = bisect.bisect_right(keys, v) - 1
    if i < 0: return '?'
    a, n = syms[i]; return n if a == v else '%s+0x%x' % (n, v - a)
R, K = Image('rrr'), Image('reken')
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
def ops(ins):
    out = []
    for o in ins.operands:
        if o.type == capstone.x86.X86_OP_IMM: out.append(o.imm & 0xffffffff)
        if o.type == capstone.x86.X86_OP_MEM: out.append(o.mem.disp & 0xffffffff)
    return out
seen = {}
for spec in sys.argv[1:]:
    ra, ka, n = (int(x, 0) for x in spec.split(':'))
    a = list(md.disasm(R.read(ra, n), ra)); b = list(md.disasm(K.read(ka, n), ka))
    for x, y in zip(a, b):
        if x.mnemonic != y.mnemonic: print('MNEMONIC DIFF', hex(x.address), x.mnemonic, y.mnemonic); break
        for u, v in zip(ops(x), ops(y)):
            if u != v and (u >= 0x10000 or v >= 0x10000):
                if x.mnemonic in ('call', 'jmp') or x.mnemonic.startswith('j'):
                    if u - x.address == v - y.address: continue
                seen.setdefault(u, set()).add(sym(v))
for u in sorted(seen): print('0x%05x  %s' % (u, ' / '.join(sorted(seen[u]))))
