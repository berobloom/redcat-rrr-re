/* rcpcx.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\rcpcx.c): PCX/PCC loading, saving and the
   palette fades. The `winlib` rows of rrr_libmap.tsv in this range are 0x23290-0x233f3,
   0x234c6-0x23502, 0x23544-0x23595, 0x2365e-0x2369f and 0x23c7a-0x23ce4 (9 functions, 667 bytes, the
   same bytes as REKEN's copy; names from REKEN's debug info - a lower-case `name_` is a register call
   written without the `_`, an upper-case name is __pascal, cf. FADE_AWAY's `ret 0xc` at 0x23337 and
   SET_PCX_PALETTE's `ret 4` at 0x234d6).
   All nine `winlib` functions of the module are written and MATCH: xvga_set_palette 0x23290-0x2329e,
   FADE_AWAY 0x2329e-0x2333a, FADE_IN 0x2333a-0x233f3, SET_PCX_PALETTE 0x234c6-0x23502,
   UNPACK_PCC_FILE_SCREEN 0x23544-0x23595, UNPACK_PCC_FILE_BUFFER2 0x2365e-0x2368e,
   UNPACK_PCC_BUFFER_BUFFER 0x2368e-0x2369f, save_pcx_file 0x23c7a-0x23cbe, save_gif_file
   0x23cbe-0x23ce4.
   Not in this file: the ranges rrr_libmap.tsv gives as `unknown` (0x233f3-0x23445, 0x23502-0x23544,
   0x23595-0x2365e, 0x23ce4-0x23f2c) and as `davilex-diff` (0x23445-0x234c6, 0x2369f-0x23c7a: RRR's
   own rcpcx.c variants, which REKEN's bytes are not). */
#include <string.h>

/* Fastgraph 4.03 (rrr_libmap.tsv rows `libmatch`): SETDACS.ASM at 0x3211f (pal.c names its public
   _fg_setdacs), MEASURE.ASM at 0x3215d-0x321f4 and STALL.ASM at 0x321f4-0x32241. The last two have
   no names-file entry and no RRR public, so they keep rrr.h-style placeholders; the calls fix up to
   their addresses (check.sh lists both as `unnamed` proposals, not WRONG). MEASURE.ASM's code takes
   no argument and returns a BIOS-tick based count in EAX (0x32171 `xor ah,ah; int 0x1a`), STALL.ASM's
   takes one count pushed (0x321f7 `mov ecx,[ebp+8]`) and returns nothing (0x321f7 `mov ecx,[ebp+8]`, `jecxz`). SPECULATIVE names. */
extern void __cdecl fg_setdacs(int colour, int n, void *rgb);   /* 0x3211f, __cdecl (pal.c) */
extern int  fn_3215d(void);                             /* Fastgraph MEASURE.ASM */
extern void __cdecl fn_321f4(int n);                            /* Fastgraph STALL.ASM */
extern void __cdecl fg_makepcx(int x0, int x1, int y0, int y1, char *name);  /* 0x20d1f, MAKEPCX.ASM */
extern void __cdecl fg_makegif(int x0, int x1, int y0, int y1, char *name);  /* 0x322bb, MAKEGIF.ASM */

/* The game's own screen geometry (src/rrr.h 199-248): the buffer plus its two shorts. Declared
   byte-pointed here because rcpcx.c does arithmetic on it and Watcom rejects `void *` arithmetic. */
extern short screen_w, screen_h;                        /* 0x7f95e, 0x7f962 */
extern unsigned char *screen_buf;                       /* 0x7f954 */

/* src/rrr.h's `palette[256][3]`, the game's own DAC mirror. */
extern unsigned char palette[768];                      /* 0x7fd38 */

/* pal.c (the previous WINLIB module): installed by SET_PCX_PALETTE's second arm. */
void __pascal SET_VGA_PALETTE(unsigned char *rgb, int n);   /* 0x23293 */

/* The one place RRR's rcpcx.c reaches Fastgraph's DAC write: EAX = the rgb table, EDX = the count and
   EBX = the first colour (0x233c6-0x233cf at FADE_IN's call site), and the three are pushed in that
   order at 0x23296-0x23298 so the cdecl call reads (EBX, EDX, EAX) = fg_setdacs(colour, n, rgb) -
   SETDACS.ASM takes count at [ebp+0xc] and rgb at [ebp+0x10], CONFIRMED by pal.c. So the Davilex
   wrapper's order is (rgb, n, colour), like SET_VGA_PALETTE's (rgb, n). The `push ecx` at 0x23291 is
   a 4th frame slot that is never read; every spelling tried leaves or takes it (see nearmiss). */
void xvga_set_palette(unsigned char *rgb, int n, int colour)
{
    fg_setdacs(colour, n, rgb);
}

/* __pascal (pal, colours, steps): fade the palette in pal down towards black. The 768-byte working
   copy is taken once, before the repeat loop (0x232ac `mov ecx,0x300` and the inline rep movsd/movsb),
   MEASURE.ASM runs first of all (0x232a7) and its count is divided by 4 (0x232cc-0x232d6: `sar/shl/
   sbb/sar`, C's signed /4) and kept in EDI for the STALL call in every round.
   MEASURE.ASM's count is kept raw across the copy (0x232ba `mov edx,eax`) and divided after it, so
   the source assigns the delay after the memcpy: `delay = fn_3215d(); memcpy(...); delay = delay / 4;`
   (dividing in the initialiser puts the divide before the copy, 9 rows).
   The fade is driven by one variable EBP that holds 0 and is zeroed once (0x232db `xor ebp,ebp`): it
   supplies the repeat loop's `changed` (0x232dd `mov esi,ebp`), both loop inits (0x232df, 0x232e1),
   the value every byte is compared against (0x232e9 `cmp cl, byte [esp+eax]`) and the first colour of
   xvga_set_palette (0x2331a). A literal 0 in all five places gives FADE_IN's register pattern instead
   (xor edi/xor ebx, 9 rows), so the source names it - `to` here, fade to black. Its type: `char` or
   `unsigned char` keeps the byte compare in CL (0 rows); `int` MATCHes only with a literal 0 in the
   compare (also 0 rows - WCC then reuses its live zero register as the byte operand), and `short` costs
   the movsx (5 rows). So a byte-sized `to` is LIKELY, not CONFIRMED.
   Loop bounds: steps (param 3, [esp+0x310]) against a 32-bit EBX counter, colours * 3
   (0x232ff `lea edx,[edx+edx*2]`, the param is a short, 0x232f7 `movsx`) against EAX. The repeat test
   is on ESI (0x2332a `test esi,esi; jne` back into the loop head, which re-zeroes the three).
   The line: FADE_AWAY's own tail is shared with FADE_IN (0x23334). */
void __pascal FADE_AWAY(unsigned char *pal, short colours, short steps)
{
    unsigned char work[768];
    unsigned char to;
    int changed;
    int i;
    int j;
    int delay;

    delay = fn_3215d();
    memcpy(work, pal, 768);
    delay = delay / 4;
    to = 0;
    do {
        changed = to;
        for (i = to; i < steps; i++)
            for (j = to; j < colours * 3; j++)
                if (work[j] != to) {
                    changed = 1;
                    work[j]--;
                }
        xvga_set_palette(work, 256, to);
        fn_321f4(delay);
    } while (changed);
}

/* __pascal (pal, colours, steps): the same loop fading up - the working copy starts empty
   (0x2335f `memset` 0x2e670 with EDX = 0, ECX = 0x300) and every byte is raised while the source
   palette still has more of it (0x2338c `lea edx,[ecx+1]; cmp edx,esi; jg`, i.e. `work[j] + 1 <=
   pal[j]`, both bytes read with movzx). The count/4 delay goes to a stack slot (0x2336e
   `mov [esp+0x300],eax`) and is pushed from there each round (0x233d4), unlike FADE_AWAY's register.
   Here the loop counters are 16-bit - BX with `movsx eax,bx` for the byte index (0x233a4) and the
   outer counter in a slot at [esp+0x304] (0x233ae `inc dword`, 0x233bc `cmp ax, word [esp+0x318]`) -
   and the fade flag is EDI, tested as DI (0x233e3 `test di,di`), so a `short`. EBP holds the palette
   parameter, cached from the slot before anything else runs (0x23343). MEASURE.ASM runs before
   memset here too (0x2334a). The tail jumps into FADE_AWAY's epilogue (0x233ea `jmp 0x23334`). */
void __pascal FADE_IN(unsigned char *pal, short colours, short steps)
{
    unsigned char work[768];
    short changed;
    short i;
    short j;
    int delay;

    delay = fn_3215d();
    memset(work, 0, 768);
    delay = delay / 4;
    do {
        changed = 0;
        for (i = 0; i < steps; i++)
            for (j = 0; j < colours * 3; j++)
                if (work[j] + 1 <= pal[j]) {
                    changed = 1;
                    work[j]++;
                }
        xvga_set_palette(work, 256, 0);
        fn_321f4(delay);
    } while (changed);
}

/* __pascal (one 16-bit param, `ret 4`) and a two-case switch: case 0 fades the game's palette mirror
   in over 1000 steps (0x234d9-0x234e8: push palette 0x7fd38, 0x100, 0x3e8 - pascal pushes left to
   right, so FADE_IN's leftmost param is the palette), case 1 installs it at once through pal.c's
   SET_VGA_PALETTE 0x23293 (0x234f0-0x234fa), anything else does nothing (0x234d6 `ret 4`). The switch
   is what the bytes say, not an if-chain: WCC's compare chain for cases 0 and 1 is the game's
   `cmp word [esp+4],0 / jbe` then `cmp word [esp+4],1 / je` with both case blocks placed after the
   fall-through `ret 4` (0 rows, wrong=0; the if-chain spellings - `n <= 0`/`else if (n == 1)`, positive
   or negative tests, two separate ifs, signed or unsigned - hold at 7-9 rows, .work/pi/SET_PCX_PALETTE
   v.py/v2.py). CONFIRMED from the variants: the param is 16-bit (`int` costs 3 rows), the cases are
   written 0 then 1 (the reverse order costs 7) and both end in `break` (without them 2 rows);
   `short` and `unsigned short` compile the same here, so signedness is open. */
void __pascal SET_PCX_PALETTE(short n)
{
    switch (n) {
    case 0:
        FADE_IN(palette, 256, 1000);
        break;
    case 1:
        SET_VGA_PALETTE(palette, 256);
        break;
    }
}

/* ---- 0x23544 -------------------------------------------------------------------------------- */

/* The unpack helper this and the two functions below call: destination in EAX, source in EDX, so a
   register call (0x23583/0x23529). RRR's copy of it is the `unknown` row 0x233f3-0x23445, so it has
   no REKEN name to borrow and keeps its placeholder. */
extern void fn_233f3(void *dst, void *src);                   /* 0x233f3 */
extern void fn_23445(void *dst, void *src);                   /* 0x23445, the davilex-diff row */

/* The image size rcpcx.c unpacks into: three adjacent dwords at 0x80038/0x8003c/0x80040, here the
   row count, clamped to the screen height at 0x23555-0x2355e (`if (screen_h <= depth)` - the load
   comes before the `dec`, so the test is on screen_h itself). REKEN's debug info names exactly three
   data globals for rcpcx.c after its palette - `_depth`, `_width`, `_image_bytes` - adjacent at
   2:0x27028/0x2702c/0x27030 (wdbg.py globals), and the rcpcx.c block here uses three adjacent dwords
   with the second one clamped against screen_w (0x237a3-0x237ab, in the davilex-diff variant) and the
   third loaded from the word at 0x7fcfa (0x237b0). STRONGLY SUPPORTED mapping, same order. */
extern int depth;                                             /* 0x80038 */

/* __pascal (src, x, row): unpack PCC rows into the screen buffer at column x, starting at row.
   The row index in the address is `row + i`: WCC strength-reduces that sum into a second counter,
   which is why the bytes have two counters - EBX holds row+i (the param loaded at 0x23563, `inc ebx`
   per round, 0x23572 `imul eax,ebx`) and ECX counts the rounds against the global, re-read at
   0x23588 every round. `screen_buf + (screen_w * (row + i) + x)` with the inner parentheses is what
   gives the game's `lea edx,[eax+edi]` + `add eax,edx` (0x23575/0x2357e); the same expression written
   `screen_buf + screen_w * row + x` with two explicit counters is 11 rows and parenthesising it alone
   9, `screen_buf + screen_w * (row + i) + x` 3, and no spelling of two explicit counters reaches 0
   (24 variants, .work/pi/UNPACK_PCC_FILE_SCREEN v.py/v2.py). Its one caller is 0x23c63, inside the
   davilex-diff row 0x2369f-0x23c7a (E8 scan of the code object). */
void __pascal UNPACK_PCC_FILE_SCREEN(void *src, int x, int row)
{
    int i;

    if (screen_h <= depth)
        depth = screen_h - 1;
    for (i = 0; i < depth; i++)
        fn_233f3(screen_buf + (screen_w * (row + i) + x), src);
}

/* ---- 0x2365e -------------------------------------------------------------------------------- */

/* __pascal (src, dst, stride, n): the same for a plain buffer. The destination address is the
   strength-reduced `dst + stride * i`: the game takes its start value as `imul ebx, edi, 0`
   (0x2366d, stride times the initial i) plus dst, and adds stride every round (0x23682). The two
   middle parameters are (dst, stride) in that order: 0x23669 reads the stride at [esp+0x14] = the
   third parameter pushed and 0x23672 the base at [esp+0x18] = the second (the reverse order is 2 rows). */
void __pascal UNPACK_PCC_FILE_BUFFER2(void *src, char *dst, int stride, int n)
{
    int i;

    for (i = 0; i < n; i++)
        fn_23445(dst + stride * i, src);
}

/* ---- 0x2368e -------------------------------------------------------------------------------- */

/* __pascal, four params, only the last one ([esp+4], `ret 0x10`) read: an empty counting loop over
   n - 1, with the counter left in EAX. A stub - no E8 call to it anywhere in the code object. */
void __pascal UNPACK_PCC_BUFFER_BUFFER(void *a, void *b, void *c, int n)
{
    int i;

    for (i = 0; i < n - 1; i++)
        ;
}

/* ---- 0x23c7a -------------------------------------------------------------------------------- */

/* The two calls that bracket the PCX write are WINLIB mouse.c's set_bk_mouse (puts the background
   back: the cursor disappears) and get_bk_mouse (saves it and draws the cursor again), RRR's
   variants in the `unknown` row 0x295bb-0x29854; REKEN's SET_MOUSE_OFF/SET_MOUSE_ON call its
   set_bk_mouse_/get_bk_mouse_ where RRR's call these (src/lib/mouse.c, rrr_names.txt). */
extern void set_bk_mouse(void);                               /* 0x29790 */
extern void get_bk_mouse(void);                               /* 0x297c1 */
extern int mouse_on;                                          /* 0x80cf8, REKEN mouse.c `_mouse_on` */

/* A register call (REKEN `save_pcx_file_`, no stack parameters read, `ret` with no byte count).
   The five pushes at 0x23c8c-0x23ca1 are Fastgraph's, right to left, so the source order is
   fg_makepcx(0, screen_w - 1, 0, screen_h - 1, name) exactly as main.c's make_screenshot 0x1075a spells
   it, and `add esp,0x14` (20 bytes) says __cdecl. Its one caller is 0x1f139 (WINLIB, E8 scan). */
int save_pcx_file(char *name)
{
    if (mouse_on)
        set_bk_mouse();
    fg_makepcx(0, screen_w - 1, 0, screen_h - 1, name);
    if (mouse_on)
        get_bk_mouse();
    return 0;
}

/* ---- 0x23cbe -------------------------------------------------------------------------------- */

/* The same with Fastgraph MAKEGIF.ASM (public _fg_makegif 0x322bb, `push ebp; mov ebp,esp;
   sub esp,0x6c`, five pushed arguments and `add esp,0x14` at our call site); no E8 call to it. */
int save_gif_file(char *name)
{
    fg_makegif(0, screen_w - 1, 0, screen_h - 1, name);
    return 0;
}
