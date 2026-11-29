/* notes.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\notes.c): note frequency -> pitch-table
   index. Only one function of this module is byte-identical to REKEN's copy in RRR.EXE: find_note
   0x35460-0x354cb (107 B), the module's only `soundlib` row in rrr_libmap.tsv. REKEN's debug info
   writes `find_note_`; the trailing `_` is WCC's register-call decoration, so the C name has none.
   The next row, 0x354cb-0x35614, is automato.c.
   Lower-case name with no arguments pushed: a Watcom register call, the single argument in EAX, the
   result in EAX; WCC saves the argument registers the body clobbers (push ebx ecx edx esi edi,
   0x35460-0x35464). */

/* STRONGLY SUPPORTED (name): REKEN's debug info gives notes.c one global, _pitch_table at REKEN data
   run 2 offset 0x114a8 (REKEN's data object base 0x40000, so REKEN's code reads 0x514a8); RRR.EXE's
   copy of this function reads 0x6a4f8, 84 descending dwords 3424, 3232, ... , 28 - halving from
   hi = 83 is exactly the module's own bound. The next table (0x6a648, 3399, 3209, ...) is a second,
   slightly detuned copy. */
extern int pitch_table[];   /* 0x6a4f8, REKEN's _pitch_table */

/* CONFIRMED (codegen, 2026-11-30): the tolerance test is written with the TABLE expression on the
   left of both comparisons - `pitch_table[mid] - 2 <= note && pitch_table[mid] + 2 >= note` gives the
   game's `mov edi,[mid] ; sub edi,2 ; cmp ebx,edi ; jl` (note as cmp destination, jump when false into
   the lo/hi arm); the equivalent `note >= pitch_table[mid] - 2 && note <= pitch_table[mid] + 2` swaps
   the operands (`cmp edi,ebx ; jg`, 4 rows), and `pitch_table[mid] - 2 > note || ... < note` with the
   arms the other way round 8-11 rows. The two counters are declared and initialised lo first (hi in
   ESI, lo in ECX): `lo = 0; hi = 83;` with `int lo, hi, mid;`; `hi` first keeps 5 rows. */

int find_note(int note)
{
    int lo, hi, mid;

    if (note < 26 || note > 3426)
        return 254;
    lo = 0;
    hi = 83;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        if (pitch_table[mid] - 2 <= note && pitch_table[mid] + 2 >= note)
            return mid;
        else {
            if (note < pitch_table[mid])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return 254;
}
