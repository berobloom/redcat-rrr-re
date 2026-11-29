/* rcpcx.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\rcpcx.c): PCX/PCC loading, saving and the
   palette fades. The `winlib` rows of rrr_libmap.tsv in this range are 0x23290-0x233f3,
   0x234c6-0x23502, 0x23544-0x23595, 0x2365e-0x2369f and 0x23c7a-0x23ce4 (9 functions, 667 bytes, the
   same bytes as REKEN's copy; names from REKEN's debug info - a lower-case `name_` is a register call
   written without the `_`, an upper-case name is __pascal, cf. FADE_AWAY's `ret 0xc` at 0x23337 and
   SET_PCX_PALETTE's `ret 4` at 0x234d6).
   All four in the first block are written and MATCH: xvga_set_palette 0x23290-0x2329e,
   FADE_AWAY 0x2329e-0x2333a, FADE_IN 0x2333a-0x233f3, SET_PCX_PALETTE 0x234c6-0x23502.
   Not in this file: the ranges rrr_libmap.tsv gives as `unknown` (0x233f3-0x23445, 0x23502-0x23544,
   0x23595-0x2365e, 0x23ce4-0x23f2c) and as `davilex-diff` (0x23445-0x234c6, 0x2369f-0x23c7a: RRR's
   own rcpcx.c variants, which REKEN's bytes are not), plus the rest of the module
   (UNPACK_PCC_FILE_SCREEN 0x23544, UNPACK_PCC_FILE_BUFFER2 0x2365e, UNPACK_PCC_BUFFER_BUFFER
   0x2368e, save_pcx_file 0x23c7a, save_gif_file 0x23cbe). */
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
