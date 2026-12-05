/* stdlib.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\stdlib.c): the argument scan and the
   mem_images list (the RC images to page in/out for a set of animations). Six `winlib` rows in
   rrr_libmap.tsv, 0x1bc7f-0x1be41 in RRR.EXE, the same bytes as REKEN's copy; names from REKEN's
   debug info (it writes the register calls with WCC's trailing `_`, so the C names have none).
   Also do_exit_proc 0x1be41 (2026-12-05: REKEN's copy differs, Stedentocht's topo.exe has it byte for
   byte and names it). Also fatal_exit 0x1be78 (src's rc_error; topo names it), and the
   module's _DATA with RRR's two extra string pointers.
   The upper-case entries are __pascal (arguments pushed left to right, the callee pops them:
   ADD_ARRAY_TO_ANIM_BASE 0x1bd71 `ret 8`, its two parameters read at [esp+0x10]/[esp+0x14] after
   three pushes, and the game's call sites at 0x15ca2 push anim_list first, then the set); the
   lower-case ones are register calls, which is what -3r makes an undecorated function (MATCHING.md
   section 2). */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* REKEN's names for the module's three globals (wdbg.py REKEN.EXE globals: `_anim_base_ptr`,
   `_reset_anim_base_ok`, `_anim_base`). STRONGLY SUPPORTED mapping onto RRR's addresses: REKEN
   names exactly three globals for stdlib.c and RRR's stdlib.c code touches exactly three, the count
   at 0x5fe00, the ready flag at 0x5fe04 and the list at 0x7552c (rrr_names.txt names the last two
   mem_images_count and mem_images). */
int  anim_base_ptr = 0;           /* 0x5fe00 */
char reset_anim_base_ok = 0;      /* 0x5fe04 */
/* RRR's stdlib.c _DATA goes on with two string pointers that topo's (8 bytes) does not have: the
   console format and the heading fatal_exit prints (0x5fe05/0x5fe09, unaligned, pointing at the
   module's first CONST strings 0x51af4/0x51b07). Their names are SPECULATIVE. */
char *fatal_format = "\afatale fout: %s.\n";                                      /* 0x5fe05 */
char *fatal_heading = "Het programma kon niet verder gaan vanwege de volgende fout:\n"; /* 0x5fe09 */
extern int  anim_base[];          /* 0x7552c */

extern void rc_error(char *fmt, ...);     /* 0x1be78 = fatal_exit below */

/* The guard and the argument order are the game's: 0x1bc88 `test dx,dx; je` the shared epilogue,
   and 0x1bc97/0x1bc99 put the option in EDX and argv[i] in EAX, so the option is stricmp's second
   argument. Dropping the guard costs 2 rows and the order 7. */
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
    unsigned short j;      /* 0x1bd23 `movzx eax,dx`: an `int j` costs 15 rows, a short one 1 */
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

    /* the empty increment is what gives the game's `jmp test` at 0x1bd7e and its bottom test; a
       `while` here keeps a top test and costs 13 rows, and puts the two parameters in the wrong
       registers (the game: EDI = set, EBP = list) */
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
    short n;              /* 0x1bdb8 `mov bx,[ebx]`: WCC reads the int element as a 16-bit load */
    int image;          /* 0x1bdca `movsx edi, word [...]`: a short holder stores into DI only */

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

/* The other modules' functions this one calls, under the names rrr_names.txt gives them. */
extern void fast_snd_exit(void);      /* 0x20cdf, SOUNDLIB easy.c (a register call) */
extern void __pascal UNINSTALLINT9(void);   /* 0x26a73, WINLIB int9v2.c: __pascal, which clobbers EBX - do_exit_proc saves it (0x1be41 `push ebx`) */
extern void disable_vb(void);         /* 0x1f579, WINLIB rctools.c */
/* Fastgraph 4.03 (libmatch, byte for byte): 0x28a88 MOUSEFIN.ASM _fg_mousefin (CONFIRMED 2026-12-05 by
   RKLEUR's debug info) and 0x28ac1 SETMODE.ASM _fg_setmode, both cdecl (0x1be2b `push 3` with an
   `add esp,4` after). */
void __cdecl fg_mousefin(void);
int __cdecl fg_setmode(int mode);
extern int check_mouse_installed(void);   /* 0x29a02, WINLIB mouse.c (topo's do_exit_proc calls it here) */
extern int check_init_xvga_lib(void);     /* 0x1f21c, WINLIB rctools.c (likewise) */
extern void exit(int status);         /* 0x20cf1, CLIB3R.LIB module exit: a register call, so the
                                          game passes it in EAX (0x1be35) */

void __pascal DO_USER_EXIT(int code)
{
    fast_snd_exit();
    UNINSTALLINT9();
    disable_vb();
    fg_mousefin();
    fg_setmode(3);
    exit(code);
}

/* 0x1be41. do_exit_proc (CONFIRMED: topo's stdlib.c `do_exit_proc_`, 55 bytes byte-identical; REKEN's
   differs). DO_USER_EXIT's shutdown without the exit, and with the mouse and the text mode only when
   they were set up. */
void do_exit_proc(void)
{
    fast_snd_exit();
    UNINSTALLINT9();
    disable_vb();
    if (check_mouse_installed())
        fg_mousefin();
    if (check_init_xvga_lib())
        fg_setmode(3);
}

/* 0x1be78, fatal_exit_ (topo's stdlib.c names it, after do_exit_proc_; src's callers call it
   rc_error). Shuts everything down as do_exit_proc does, prints the message to the console and to
   DEBUG.TXT (forcing the log on) and exits with -1. */
extern int  debug_file_ok;                  /* 0x5ff3c, rctools.c */
extern void debugmsg(char *fmt, ...);       /* 0x1f063, rctools.c */

void fatal_exit(char *fmt, ...)
{
    char text[400];
    va_list args;

    va_start(args, fmt);
    vsprintf(text, fmt, args);
    va_end(args);
    fast_snd_exit();
    UNINSTALLINT9();
    disable_vb();
    if (check_mouse_installed())
        fg_mousefin();
    if (check_init_xvga_lib())
        fg_setmode(3);
    printf(fatal_format, text);
    debug_file_ok = 1;
    debugmsg("\n");
    debugmsg("-------------------------------------------------------------------\n", text);
    debugmsg("%s\n", fatal_heading);
    debugmsg("%s\n", text);
    debugmsg("-------------------------------------------------------------------\n", text);
    debugmsg("\n");
    exit(-1);
}
