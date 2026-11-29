/* support.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\support.c): whole-file loading and the
   DOS low-memory allocator built on DOS int 31h blocks. rrr_libmap.tsv's `soundlib` rows for this
   module in RRR.EXE: fload 0x2a6c0-0x2a735, floadlow 0x2a735-0x2a781, realalloc 0x2a78b-0x2a7d4,
   setvbuffersize 0x2a7da-0x2a833, realfree 0x2a833-0x2a8a1; all five bytes equal REKEN's copy
   (evidence reken) - REKEN holds them at code-object addresses 0x271c3 (fload_), 0x2728e
   (realalloc_) and 0x27336 (realfree_), and RRR's copy differs only in its data bases.
   Two ranges of REKEN's module are NOT in this file because the libmap does not own them for
   soundlib: 0x2a781-0x2a78b (`unknown`, 10 bytes) is `jmp 0x2764c` (clib malloc) + `jmp 0x2a090`
   (clib free), where REKEN's debug info lists memalloc_ 1:0x17284 and memfree_ 1:0x17289, 5 bytes
   each in that order; and 0x2a7d4-0x2a7da (`unknown`, 6 bytes) is `mov [0x6045c],eax; ret`, where
   REKEN lists allow_vbuffer_ 1:0x172d7, 6 bytes (STRONGLY SUPPORTED for all three: same size, same
   order and the same neighbours in both executables; writing them here would add rows the check does
   not compare, since rrr_names.txt has no entry for those ranges).
   REKEN's debug info writes every name with a trailing `_`: Watcom register calls, arguments in
   EAX, EDX, EBX, ECX (MATCHING.md section 2), result in EAX. */

#include <stdio.h>
#include <stdlib.h>

/* support.c's own globals, under REKEN's names (wdbg.py globals for REKEN.EXE; his data object base
   is 0x40000, so _lowmemcount 2:0x07328 reads as 0x47328 in REKEN's code, where RRR reads 0x60458 -
   CONFIRMED by these functions' own fixups, byte-identical apart from the base). The two arrays are
   pinned the same way: REKEN reads _lowmemselect 2:0x2b930 = 0x6b930 with `add edx,0x6b930` in
   realalloc_ (0x272a7) and _lowmemloc 2:0x2b530 = 0x6b530 in realfree_ (0x2734b), so in RRR
   lowmemloc = 0x844f4 and lowmemselect = 0x848f4 (CONFIRMED: same two instructions, and 0x848f4 -
   0x844f4 = 0x400 = 256 dwords, as REKEN's 0x6b930 - 0x6b530). realalloc_'s `mov [ecx*4+0x844f0]`
   (REKEN 0x6b52c) is that same array with the index folded by -4, not a third global. */
extern int    lowmemcount;      /* 0x60458 */
extern int    vbuffer_allowedp; /* 0x6045c, right after lowmemcount here as in REKEN */
extern void  *lowmemloc[256];   /* 0x844f4 */
extern short  lowmemselect[256];/* 0x848f4, read through movsx (0x2a853) so signed */

/* davilex-asm, C:\PROTMOD\SOUNDLIB\...\doscalls.asm (rrr_libmap.tsv): AllocLowMem(size, &sel) rounds
   size up to 16-byte paragraphs, asks DOS (int 0x31 AX=0x100) for a block, stores its selector as a
   WORD at the second argument and returns the linear address, or 0; FreeLowMem(sel) is int 0x31
   AX=0x101 (0x2a8a4-0x2a8db and 0x2a8db-0x2a8f9, CONFIRMED from their bytes). */
extern void *__cdecl _AllocLowMem(unsigned long size, short *sel);   /* 0x2a8a4 */
extern void  __cdecl _FreeLowMem(int sel);                           /* 0x2a8db */

extern void debug_printf(char *fmt, ...);   /* 0x1f063, WINLIB rctools.c (debugmsg in REKEN) */

void *realalloc(unsigned long size);        /* below, 0x2a78b: floadlow needs it first */

/* CONFIRMED (2026-11-30, .work/pi/fload/v.py): the locals are declared `unsigned long n;` before
   `FILE *fp;` - WCC lays the first-declared local at the highest slot (MATCHING.md s.2), so this is what
   puts fp at [esp] and n at [esp+4] as the game has them (0x2a6d8 / 0x2a6fc); fp first swaps the two
   stores, 6 rows. `buf` lives in EBP and its `= 0` lands after the fopen call (0x2a6d4). fread's four
   register arguments are EAX = buf, EDX = n, EBX = 1, ECX = fp (0x2a710-0x2a717). */
void *fload(char *name, unsigned long *size)
{
    unsigned long n;
    FILE *fp;
    void *buf = 0;

    fp = fopen(name, "rb");
    if (fp) {
        fseek(fp, 0L, SEEK_END);
        n = ftell(fp);
        fseek(fp, 0L, SEEK_SET);
        buf = malloc(n);
        if (buf)
            fread(buf, n, 1, fp);
        fclose(fp);
        *size = n;
    }
    return buf;
}

/* The same body with the low-memory allocator instead of malloc; WCC merges the shared tail, so
   floadlow's own code ends `call realalloc; jmp 0x2a70a` into fload's `test eax,eax`. CONFIRMED
   (2026-11-30, .work/pi/floadlow/v.py): that merge only happens when the twins get the same frame, so
   the declaration order above matters here too - with fload already right, the old order in this
   function cost 19 rows and 30 extra bytes of private tail. */
void *floadlow(char *name, unsigned long *size)
{
    unsigned long n;
    FILE *fp;
    void *buf = 0;

    fp = fopen(name, "rb");
    if (fp) {
        fseek(fp, 0L, SEEK_END);
        n = ftell(fp);
        fseek(fp, 0L, SEEK_SET);
        buf = realalloc(n);
        if (buf)
            fread(buf, n, 1, fp);
        fclose(fp);
        *size = n;
    }
    return buf;
}

void *realalloc(unsigned long size)
{
    void *p = 0;

    if (lowmemcount < 256) {
        p = _AllocLowMem(size, &lowmemselect[lowmemcount]);
        if (p)
            lowmemloc[lowmemcount++] = p;
    }
    return p;
}

int setvbuffersize(FILE *fp, int size)
{
    if (vbuffer_allowedp) {
        char *buf = realalloc(size);
        if (!buf) {
            debug_printf("failed to alloc size %d\n", size);
            return 2000;
        }
        debug_printf("setting vbuffer to size %d\n", size);
        setvbuf(fp, buf, _IOFBF, size);
    }
    return 0;
}

void realfree(void *p)
{
    int i;

    for (i = 0; i < lowmemcount; i++) {
        if (p == lowmemloc[i]) {
            _FreeLowMem(lowmemselect[i]);
            lowmemcount--;
            lowmemloc[i] = lowmemloc[lowmemcount];
            lowmemselect[i] = lowmemselect[lowmemcount];
            return;
        }
    }
}
