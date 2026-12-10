"""follower_tick 0x167aa head shapes for owprefix.py (2026-12-10): a holder m of n << 4 / n * 16 / n, then
reassigned. 405 of the 1350 give the game's head under random OW orders:
  owprefix.py THIS follower_tick '98(ba00000000|bb..000000)*89(c6|c7|c3|c1|c2)(ba00000000|bb..000000)*48(ba00000000|bb..000000)*c1e[0-7]04' --upto e800000000 --samples 150
The function text is taken from src/shadeobj.c, without any `t = n << 4;` line already in it."""
import os
import re
R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
src = open(os.path.join(R, 'src/shadeobj.c')).read()
cur = src[src.index('int follower_tick(short n)'):]
cur = re.sub(r'    t = n (<< 4|\* 16);\n', '', cur)
CALL = '    t = check_object_nr(n - 1, "shadeobj.c", __LINE__);\n'
BODIES = []
seen = set()
for ty in ['int', 'unsigned', 'long']:
    for first in ['m = n << 4;', 'm = n * 16;', 'm = n * sizeof(struct object);', 'm = (int)n << 4;', 'm = n;']:
        for second in ['', 'm = n - 1;', 'm = n;', 'm = t;', 'm = 0;']:
            for arg in ['n - 1', 'm', 'm - 1', '(m = n - 1)', 'm = n - 1', '(m = n) - 1']:
                for after in ['', '    m = t;\n', '    m = 0;\n']:
                    p = '    %s\n' % first + ('    %s\n' % second if second else '')
                    s = cur.replace('    int t;\n', '    int t;\n    %s m;\n' % ty)
                    s = s.replace('#line 16 "shadeobj.c"\n', p + '#line 16 "shadeobj.c"\n')
                    s = s.replace(CALL, '    t = check_object_nr(%s, "shadeobj.c", __LINE__);\n' % arg + after)
                    if s in seen:
                        continue
                    seen.add(s)
                    BODIES.append(('%s|%s|%s|%s|%s' % (ty, first, second, arg, after.strip()), s))
BODIES.insert(0, ('t = n << 4 (the kept form)', cur.replace('#line 16 "shadeobj.c"\n', '    t = n << 4;\n#line 16 "shadeobj.c"\n')))
