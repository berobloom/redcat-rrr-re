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

/* The anim struct and its frames: only what the code reads is fixed - a word at +0 that counts the
   frames and a pointer at +4 to them (ADD_ARRAY_TO_ANIM_BASE 0x1bd82 sizes the struct at 8 bytes),
   and each frame is 4 bytes with the RC image number as a short at +2 (0x1bd0d `mov cx,
   [eax+ecx*4+2]`). The other two slots are named by their position only. SPECULATIVE names. */
typedef struct { short f0; short image; } anim_frame;
typedef struct { short nframes; short f2; anim_frame *frames; } anim;

void __pascal ADD_ANIM_BASE(anim *a)
{
    short i;
    unsigned short j;
    short image;

    if (!reset_anim_base_ok)
        rc_error(" %s(%d) : anim base not properly reset.", "stdlib.c", 69);
    for (i = 0; i < a->nframes; i++) {
        image = a->frames[i].image;
        for (j = 0; j < anim_base_ptr; j++)
            if (anim_base[j] == image)
                goto seen;
        if (anim_base_ptr + 1 >= 10000)
            rc_error(" %s(%d) : too many mem_images ", "stdlib.c", 81);
        anim_base[anim_base_ptr++] = image;
    seen:;
    }
}

/* The set is a -1-terminated array of anim numbers; the list is the anim array (8-byte entries).
   REKEN's parameter order (CONFIRMED by the pascal slots - the set is the one at entry [esp+4], and
   by its game call sites, e.g. 0x15ca2 `push anim_list; push object_anims`). */
void __pascal ADD_ARRAY_TO_ANIM_BASE(anim *list, int *set)
{
    short i;

    for (i = 0; set[i] != -1; )
        ADD_ANIM_BASE(&list[set[i++]]);
}

/* As ADD_ARRAY_TO_ANIM_BASE, but first gives every odd frame its even neighbour's image (the game
   loads frames[j].image only when (j & 1) == 0, 0x1bdbf `test dl,1`, and stores that register back
   every round), so a set pages in half the images. */
void __pascal ADD_DEMI_ARRAY_TO_ANIM_BASE(anim *list, int *set)
{
    short i;
    short j;
    short n;
    int image;

    for (i = 0; set[i] != -1; ) {
        n = set[i];
        for (j = 0; j < list[n].nframes; j++) {
            if (!(j & 1))
                image = list[n].frames[j].image;
            list[n].frames[j].image = image;
        }
        ADD_ANIM_BASE(&list[set[i++]]);
    }
}
