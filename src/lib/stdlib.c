/* stdlib.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\stdlib.c): the argument scan and the
   mem_images list (the RC images to page in/out for a set of animations). Six `winlib` rows in
   rrr_libmap.tsv, 0x1bc7f-0x1be41 in RRR.EXE, the same bytes as REKEN's copy; names from REKEN's
   debug info (it writes the register calls with WCC's trailing `_`, so the C names have none).
   Not in this file: 0x1be41-0x1bf6b, the row rrr_libmap.tsv calls `unknown` - REKEN names two more
   stdlib.c functions, do_exit_proc_ and fatal_exit_, and the code there is a longer variant of
   DO_USER_EXIT (it probes two more calls before the mode switch), but it is not proven equal to
   REKEN's bytes, so it is left out.
   The upper-case entries are __pascal (arguments pushed left to right, the callee pops them:
   ADD_ARRAY_TO_ANIM_BASE 0x1bd71 `ret 8`, its two parameters read at [esp+0x10]/[esp+0x14] after
   three pushes, and the game's call sites at 0x15ca2 push anim_list first, then the set); the
   lower-case ones are register calls, which is what -3r makes an undecorated function (MATCHING.md
   section 2). */
#include <string.h>

/* REKEN's names for the module's three globals (wdbg.py REKEN.EXE globals: `_anim_base_ptr`,
   `_reset_anim_base_ok`, `_anim_base`). STRONGLY SUPPORTED mapping onto RRR's addresses: REKEN
   names exactly three globals for stdlib.c and RRR's stdlib.c code touches exactly three, the count
   at 0x5fe00, the ready flag at 0x5fe04 and the list at 0x7552c (rrr_names.txt names the last two
   mem_images_count and mem_images). */
extern int  anim_base_ptr;        /* 0x5fe00 */
extern char reset_anim_base_ok;   /* 0x5fe04 */
extern int  anim_base[];          /* 0x7552c */

extern void rc_error(char *fmt, ...);     /* 0x1be78, WINLIB rctools.c */

short check_arg_strs(char *opt, short argc, char **argv)
{
    short i;

    if (argc) {
        for (i = 1; i < argc; i++)
            if (!stricmp(argv[i], opt))
                return i;
    }
    return 0;
}

void __pascal RESET_ANIM_BASE(void)
{
    short i;

    anim_base_ptr = 0;
    for (i = 0; i < 10000; i++)
        anim_base[i] = -1;
    reset_anim_base_ok = 1;
}
