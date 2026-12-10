/* shadeobj.c: 0x167aa-0x16944, one function. CONFIRMED boundary: its __FILE__ string 'shadeobj.c'
   starts a fresh string block at 0x51750 (one padding byte, 0x5174f, after raceanim.c's last
   string), 'illegal shade object : %d following :%d' follows it with no gap, and the callbacks'
   'illegal object : %d ' starts a new block at 0x51784 (padding byte 0x51783) - so the module ends
   with follower_tick. That is also why the game gives follower_tick its own pop/ret at 0x1693a
   while smoke_tick (0x16e46) jumps into dropped2_tick's epilogue at 0x17b5b: one object shares an
   epilogue, two do not. The callbacks are in src/shadeobj2.c. */

#include "rrr.h"

/* ---- 0x167aa -------------------------------------------------------------------------------- */

/* differs: 7 rows (2026-12-10; was 9), and regswap.py says they are ONE register tie: exchanging
   conflicts 41 and 53 of sort 1 (both savings 2) gives 0 rows, length and all. Left are the
   `frame = 32` store's EAX/EDX mirror, the animset lookup's EAX/ESI mirror and the boundary push row.
   The head is the game's now: `t = n << 4;` is a dead store (t is the call's result one line on),
   but CSE (cse.c ProcessExpr, RESULT_DIES) has already moved its `shl` into a temp that the later
   objects[n] index reuses, so n << 4 is computed before the call (`cwde; mov esi,eax; dec eax;
   shl esi,4`). Without it the extended n lives across the call and no allocation order gives the
   game's head (5330 moves, 1500 random orders). The `a`/`x` holders came from decomp-permuter and
   only pay together (both 7; `a` alone 36, `x` alone 19, `t = n << 4` alone 17).
   41 -> 13 rows came earlier from the damage/fuel test: the game's fall-through arm is the 32 store,
   so it wrote the negated-and form `!(damage > 0 && fuel > 0)` (30 rows more as `<= 0 ||`). The
   module split (its own epilogue, header above) took 4 more. The full record is in src/nearmiss.txt. */
int follower_tick(short n)
{
    short k;
    int t;
    int x;
    struct animset *a;

    t = n << 4;
#line 16 "shadeobj.c"
    t = check_object_nr(n - 1, "shadeobj.c", __LINE__);
    sprites[objects[n].sprite].mode = 6;
    if (objects[n].period == -1)
        return 0;
    if (t < 0 || t > 5)
        rc_error("illegal shade object : %d following :%d", (int)n, t);
    bodies[n].x = bodies[t].x;
    bodies[n].y = bodies[t].y;
    bodies[n].z = 0;
    bodies[n].f1c = -100000;
    objects[n].anim = 4;
    if (!(stats[bodies[t].stats].damage > 0 && stats[bodies[t].stats].fuel > 0))
        objects[n].frame = 32;
    else
        objects[n].frame = stats[bodies[t].stats].heading & 31;
    a = &animset[objects[n].anim];
    k = a->steps[objects[n].frame].frame;
    x = (bodies[n].x >> 16) - frames[k].f8;
    objects[n].x = x - 16;
    objects[n].y = (bodies[n].y >> 16) - (bodies[n].z >> 16) - frames[k].fa;
    return 0;
}


