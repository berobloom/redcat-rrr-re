/* pal.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\pal.c): the VGA DAC palette through Fastgraph.
   0x32241-0x322a4 in RRR.EXE - RESET_VGA_PALETTE, GET_VGA_PALETTE, SET_VGA_PALETTE; the whole module,
   the same bytes as REKEN's copy (rrr_libmap.tsv, evidence reken). Names from REKEN's debug info.
   The upper-case entries are __pascal: arguments pushed left to right, the callee pops them (ret 8).
   SET_VGA_PALETTE ends by jumping into GET_VGA_PALETTE's epilogue at 0x3228d, so all three have to
   sit in one object; WCC shares the epilogue.
   CONFIRMED (code): the slot order - at entry [esp+4] is the rightmost and [esp+8] the leftmost
   parameter. GET_VGA_PALETTE MATCHes reading its leftmost slot [esp+8] as `rgb` and its rightmost
   [esp+4] as the short count, and the game's two call sites push in that order: 0x23e6e and 0x234fa
   both `push 0x7fd38` (the game's palette[256][3]) then `push 0x100`.
   CONFIRMED (codegen): GET's count is a short (its int copy is `movsx eax, word [esp+8]`) and SET's
   is an int (SET pushes the param slot raw, `push dword [esp+8]`); the two siblings really differ.
   GET's `int count = n;` and an `int n` read once through a `(short)` cast compile the same. */

void __cdecl fg_setdacs(int colour, int n, void *rgb);  /* 0x3211f, Fastgraph 4.03 SETDACS.ASM */
void __cdecl fg_getdacs(int colour, int n, void *rgb);  /* 0x368c2, Fastgraph 4.03 GETDACS.ASM */

/* differs: 3 rows. The game materialises the short count in its own register as well:
   `mov ecx,[esp+0x308]` (the param slot, dword) then `movsx edx,cx`; every spelling that keeps that
   dword copy (int param + `short count = n;`, `short m = n; int count = m;`) also renames the two
   param registers - the game has the fill value in EBX and the count param in ECX, WCC gives EBX to
   the leftmost param - so those score 5. Tried (vbatch, .work/pi/RESET_VGA_PALETTE): while/do/for
   rotations (only `for (i = 0; i < count; )` gets the game's entry-jmp/bottom-test), short/int/char
   param types, a `(short)` cast, one or two count locals, local declaration order (23 variants,
   labels control, int-shortlocal, int-shortcast, int-twolocal, int-dowhile, int-short-dowhile,
   short-dowhile, short-for, int-for, int-short-for, char-dowhile, for-int-count, for-int-cast,
   for-int-shortlocal, for-int-shortlocal-late, for-int-twolocals, for-short-twolocals,
   for-short-boundparam, for-int-boundparam, for-shortshort-count, for-intshort-count,
   for-int-count-late, for-short-count; best 3 rows: short-for / int-for / for-int-cast and six more).
   No caller exists
   in RRR, so the parameter names are ours; the fill writes only `count` bytes of the 768-byte buffer
   that fg_setdacs then sends as 3*count DAC bytes - a Davilex bug, kept. */
void __pascal RESET_VGA_PALETTE(short n, int v)
{
    unsigned char pal[768];
    int count = n;
    int i = 0;

    for (i = 0; i < count; )
        pal[i++] = v;
    fg_setdacs(0, count, pal);
}

void __pascal GET_VGA_PALETTE(unsigned char *rgb, short n)
{
    int count = n;

    fg_getdacs(0, count, rgb);
}

void __pascal SET_VGA_PALETTE(unsigned char *rgb, int n)
{
    fg_setdacs(0, n, rgb);
}
