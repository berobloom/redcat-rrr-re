/* Davilex SOUNDLIB module `C:\PROTMOD\SOUNDLIB\wc32\mod\sndbuf.c` (REKEN's debug info names all
   12 functions and the range; reverse-engineering/analysis/rrr_libmap.tsv rows 0x1e3c5-0x1efb4,
   3,055 bytes). In RRR so far: init_buffer_snd_system 0x1e3c5, check_snd_buff 0x1e4db,
   get_free_snd_buff 0x1e51b, flush_snd_buffs 0x1e551, get_infreq_snd_buff 0x1e5ab,
   get_unclaimed_file 0x1e61f, claim_snd_file 0x1e65c, check_sound_fx 0x1e715,
   add_sound_fx 0x1e73d, add_stereo_sound_fx 0x1e9a8, play_sound_fx 0x1ec03, free_all_snds 0x1ef6d -
   all twelve functions of the module are written and the whole 0x1e3c5-0x1efb4 range is ours.
   8 of the twelve MATCH; claim_snd_file is 6 rows off and add_sound_fx, add_stereo_sound_fx and
   play_sound_fx are open (src/nearmiss.txt).
   Only play_sound_fx is called from RRR's own code (0x103c5, src/main.c:198); the other eleven are
   library-internal or unused, so their parameter lists are read from their own code.

   CONFIRMED: the two arrays this module mallocs and their records.
   snd_buff_ptr 0x7f8bc (REKEN `_snd_buff_ptr`, 2:0x26ba4) is an array of max_snd_buff_ptr 0x7f8c0
   (`_max_snd_buff_ptr`, 2:0x26ba8) records of 0x10 bytes: +0x00 sample pointer, +0x04 sample end,
   +0x08 which snd_info entry it plays (-1 = free), +0x0c a free-slot flag (1 = free). Confirmed by
   init_buffer_snd_system 0x1e447-0x1e47a (`mov [edx+eax],0`, `mov [edx+eax+8],-1`, `add eax,0x10`,
   `mov [edx+eax-4],1`), by check_snd_buff comparing +8 against its argument while +0xc is 0, and by
   every user reading +0 and +4 as (start, end) for busy_fx/get_vol_fx2/set_vol_fx2/add_fx2.
   snd_info_ptr 0x7f8b4 (REKEN `_snd_info_ptr`, 2:0x26b9c) is an array of max_snd_info_ptr 0x7f8b8
   (2:0x26ba0) records of 0x24 bytes: +0x00 file name (claim_snd_file strncpy's 0x14 = 20 bytes,
   0x1e68e `mov ebx,0x14`), +0x14 how many buffers play it (inc/dec at 0x1e795, 0x1e848, 0x1e895,
   0x1e94a), +0x1c claimed flag (0/1, 0x1e6b9, and get_unclaimed_file looks for 0), +0x20 stereo flag
   (read with movzx as a byte at 0x1e7c0/0x1e81a/0x1e916, stored as a dword at 0x1e6d6). The stride
   comes from the record-offset arithmetic WCC folds to *9 then *4: 0x1e68b `shl eax,3` +
   0x1e693 `lea esi,[edi+eax]` + 0x1e69b `shl esi,2` (= i * 0x24) and 0x1e771-0x1e781 in add_sound_fx.
   REKEN's fifth global, `_dummy` 2:0x26bac = 0x7f8c4 here, is passed as load_wave_file's SECOND
   argument (0x1e874 `mov edx,0x7f8c4`; EBX, the third, is &snd_buff_ptr[i].end): its wave_info
   header buffer: load_wave_file (dma6.c) freads the 0x2c-byte WAV header into it and stores the data
   LENGTH through the third argument, so snd_buff.end holds a length, not an end pointer. LIKELY
   `_dummy` is really a 0x2c-byte wave_info, not an int: the next global, rctools.c's msg_bk_clr, is
   at 0x7f8f0 = 0x7f8c4 + 0x2c. Declaring it char[0x2c] or int[11] changes no code and does not fix
   this module's _BSS placement either (2026-12-05), so the int stays. Its name is REKEN's.
   All five sit in one run whose delta from REKEN is +0x58d18, the same as every other sndbuf.c
   address (REKEN 1:0x0cc61 -> 0x1e3c5).
   num_tracks 0x5fe67 is src/'s (src/rrr.h, main.c sets it to 4); init_buffer_snd_system's third
   check compares the buffer count against it.

   CONFIRMED: the +0x0c flag is a FREE-slot flag, not an in-use flag. init_buffer_snd_system sets it
   to 1 for a fresh slot (0x1e46c), get_free_snd_buff returns the first slot with it SET (0x1e533
   `cmp dword [edx+eax+0xc],0; je next` - the loop advances on 0), add_sound_fx clears it when it
   takes a slot (0x1e854) and sets it back when the load fails (0x1e89e), flush_snd_buffs and
   free_all_snds only touch slots with it CLEAR and set it to 1. check_snd_buff, flush_snd_buffs and
   get_infreq_snd_buff therefore all test it the other way round from get_free_snd_buff, which is the
   one place the sense of the field is visible; the field name `avail` is ours.
   CONFIRMED: busy_fx (0x1cf21) returns a short. check_sound_fx 0x1e73a `cwde` before returning it,
   and get_infreq_snd_buff tests AX at 0x1e5de; declaring it int costs a row in flush_snd_buffs (the
   `test` at 0x1e571) and removes the cwde, both tried with vbatch.
   CONFIRMED: snd_info's +0x14 count is unsigned: get_infreq_snd_buff 0x1e5f8 `cmp esi,
   dword ptr [eax+0x14]; jbe` (unsigned below-or-equal). Making it signed costs 1 row; `int` plus an
   `unsigned` local costs 7 (src/lib/sndbuf.c vbatch .work/pi/sndbuf2/v2.py).
   CONFIRMED: add_sound_fx's last two parameters are bytes: they are spilled byte-for-byte at entry
   (0x1e743 `mov byte ptr [esp+4],dl`, 0x1e747 `mov byte ptr [esp],bl`) and re-read with movzx at
   every use (0x1e7cc, 0x1e7df, 0x1e7f8, 0x1e80f, 0x1e920). Declaring them int keeps them in registers
   and costs 2 rows plus a different prologue. The first parameter is a short: `test ax,ax; jl`
   (0x1e74a) then `movsx edx,ax` (0x1e74f) and the bound check against max_snd_info_ptr.
   CONFIRMED: add_sound_fx has three paths and the third is shorter than the second. A slot already
   holding the file (0x1e78d), a free slot (0x1e831) and the least-used slot from get_infreq_snd_buff
   (0x1e93a) each get their own copy of the n++/avail=0/file=/load_wave_file/start= sequence; the
   free-slot path tests the caller's stereo byte and busy_fx and may only raise the volume
   (0x1e8bd-0x1e90c), the infreq path jumps straight to add_fx2 (0x1e9a3 `jmp 0x1e911`) and never
   calls get_vol_fx2/set_vol_fx2, and both of them share one copy of the load-failure tail
   (0x1e88c `jne 0x1e8bd` and 0x1e99d `je 0x1e890` into 0x1e890-0x1e8b8). Only the free-slot path
   calls free() on the old sample, and it does so after storing the new file number (0x1e96f).

   add_sound_fx does not match yet (src/nearmiss.txt): 637 bytes against the game's 619, and its
   first block is close. claim_snd_file is a 6-row near miss. Neither is finished.
   play_sound_fx 0x1ec03 is the only one src/ calls (src/main.c:198);
   main.c move to REKEN's name in the same commit (the alias line in rrr_names.txt). */

#include <stdlib.h>     /* Watcom: malloc -> _nmalloc 0x2764c, free -> _nfree 0x2a090 */
#include <string.h>     /* strncpy 0x2b809 */

typedef struct snd_buff {
    char *start;                  /* 0x00 sample data, -1 = free */
    char *end;                    /* 0x04 end of the sample data */
    int file;                     /* 0x08 snd_info index, -1 = free */
    int avail;                    /* 0x0c the game's free-slot flag: 1 = free (init sets it to 1 at
                                   0x1e46c, add_sound_fx clears it at 0x1e854 when it takes the slot,
                                   flush_snd_buffs and free_all_snds set it back at 0x1e57b/0x1ef9b).
                                   get_free_snd_buff returns the first slot with it SET (0x1e533 `cmp
                                   ...,0; je next`) while check_snd_buff, flush_snd_buffs and
                                   get_infreq_snd_buff want it CLEAR. */
} snd_buff;                       /* 0x10 */

typedef struct snd_info {
    char name[20];                /* 0x00 claim_snd_file strncpy's 20 bytes here */
    unsigned n;                     /* 0x14 buffers playing this file: get_infreq_snd_buff compares
                                   it unsigned (0x1e5f8 `cmp esi,[eax+0x14]; jbe`) */
    int pad18;                    /* 0x18 */
    int claimed;                  /* 0x1c */
    int stereo;                   /* 0x20 read as a byte by the effect calls */
} snd_info;                       /* 0x24 */

/* REKEN's five globals, in REKEN's order: 2:0x26b9c, 2:0x26ba0, 2:0x26ba4, 2:0x26ba8, 2:0x26bac =
   0x7f8b4, 0x7f8b8, 0x7f8bc, 0x7f8c0, 0x7f8c4 here (delta +0x58d18, the same as the code rows). */
snd_info *snd_info_ptr;           /* 0x7f8b4, REKEN's _snd_info_ptr */
int max_snd_info_ptr;             /* 0x7f8b8, REKEN's _max_snd_info_ptr */
snd_buff *snd_buff_ptr;           /* 0x7f8bc, REKEN's _snd_buff_ptr */
int max_snd_buff_ptr;             /* 0x7f8c0, REKEN's _max_snd_buff_ptr */
int dummy_;                       /* 0x7f8c4, REKEN's _dummy */

extern int num_tracks;            /* 0x5fe67, src/rrr.h */

extern void rc_error(char *fmt, ...);     /* 0x1be78, WINLIB rctools.c: (fmt, file, line, ...) */
extern void debug_printf(char *fmt, ...); /* 0x1f063, WINLIB rctools.c (debugmsg in REKEN) */
extern void debugmsg(const char *fmt, ...);  /* 0x1f063 too: play_sound_fx calls it by REKEN's name,
                                                 cdecl; undeclared it compiled as a register call */
extern int  check_free_fx(void);          /* 0x1cb3c, dma6.c */
extern short busy_fx(char *start, char *end);       /* 0x1cf21, dma6.c: the callers test AX (0x1e571,
                                           0x1e5de) and check_sound_fx cwde's it (0x1e73a) */
extern short get_vol_fx2(char *start);    /* 0x1cee7, dma6.c, ONE argument (its definition); the
                                           `movzx dx,byte [esp+4]` before the call at 0x1e7df is vol,
                                           the comparison's left side, loaded early (EDX survives the
                                           call), and the result is compared as a word */
extern void set_vol_fx2(char *start, unsigned char vol);   /* 0x1ceab, dma6.c: `movzx edx,byte [esp+4]` */
extern void add_fx2(char *start, char *end, unsigned char vol, unsigned char stereo);
                              /* 0x1cb63, dma6.c: the stereo argument is loaded with movzx byte from the
                                 int field at +0x20 (0x1e7c0, 0x1e81a, 0x1e916) */
extern char *load_wave_file(snd_info *si, int *wi, char **len); /* 0x1d8b3, dma6.c (name, wave_info *, int *len) */
extern short check_stereo_file(char *name);           /* 0x1daa0; its result goes through cwde */
extern int  get_frequency_file(char *name);           /* 0x1da61 */
extern int  fn_1d2a0(void);                           /* 0x1d2a0, the output rate getter */

/* Line numbers and the `sndbuf.c` name are literals here, as in the other library modules
   (MATCHING.md section 2); the strings they index are IDENTICAL at 0x51ef8-0x52026. */

int init_buffer_snd_system(int nbuffs, int nsounds)
{
    int i;

    if (nsounds < 0)
        rc_error(" %s(%d) : illegale (want negatieve) waarde voor het aantal geluiden:%d\n",
                 "sndbuf.c", 54, nsounds);
    if (nbuffs < 0)
        rc_error(" %s(%d) : illegale (negatieve_ waarde voor het aantal geluids buffers in mem:%d\n",
                 "sndbuf.c", 57, nbuffs);
    if (nbuffs < num_tracks)
        rc_error(" %s(%d) : er moeten altijd evenveel membuffs zijn als tracks membuffs = %d,"
                 " tracks = %d\n", "sndbuf.c", 60, nbuffs, num_tracks);
    snd_buff_ptr = malloc(nbuffs * sizeof(snd_buff));
    if (!snd_buff_ptr)
        return 0x7d0;
    max_snd_buff_ptr = nbuffs;
    for (i = 0; i < max_snd_buff_ptr; i++) {
        snd_buff_ptr[i].start = 0;
        snd_buff_ptr[i].file = -1;
        snd_buff_ptr[i].avail = 1;
    }
    snd_info_ptr = malloc(nsounds * sizeof(snd_info));
    if (!snd_info_ptr)
        return 0x7d0;
    max_snd_info_ptr = nsounds;
    for (i = 0; i < max_snd_info_ptr; i++) {
        snd_info_ptr[i].n = 0;
        snd_info_ptr[i].claimed = 0;
        snd_info_ptr[i].stereo = 0;
    }
    return 0;
}

int check_snd_buff(int file)
{
    int i;

    for (i = 0; i < max_snd_buff_ptr; i++)
        if (!snd_buff_ptr[i].avail && snd_buff_ptr[i].file == file)
            return i;
    return -1;
}

int get_free_snd_buff(void)
{
    int i;

    for (i = 0; i < max_snd_buff_ptr; i++)
        if (snd_buff_ptr[i].avail)
            return i;
    return -1;
}

int flush_snd_buffs(void)
{
    int i;

    for (i = 0; i < max_snd_buff_ptr; i++)
        if (!snd_buff_ptr[i].avail)
            if (!busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end)) {
                snd_buff_ptr[i].avail = 1;
                snd_buff_ptr[i].file = -1;
                free(snd_buff_ptr[i].start);
            }
    return -1;
}

int get_infreq_snd_buff(void)
{
    int least = 10000000, best = -1, i;

    for (i = 0; i < max_snd_buff_ptr; i++) {
        if (snd_buff_ptr[i].avail)
            return -1;
        if (!busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end))
            if (least > snd_info_ptr[snd_buff_ptr[i].file].n) {
                best = i;
                least = snd_info_ptr[snd_buff_ptr[i].file].n;
            }
    }
    if (best < 0 || best >= max_snd_buff_ptr)
        return -1;
    return best;
}

int get_unclaimed_file(void)
{
    int i;

    for (i = 0; i < max_snd_info_ptr; i++)
        if (!snd_info_ptr[i].claimed)
            return i;
    return -1;
}

int claim_snd_file(char *name)
{
    int i;

    i = get_unclaimed_file();
    if (i == -1)
        rc_error(" %s(%d) : not enough files to claim\n", "sndbuf.c", 195);
    strncpy(snd_info_ptr[i].name, name, 20);
    snd_info_ptr[i].n = 0;
    snd_info_ptr[i].claimed = 1;
    if (snd_info_ptr[i].stereo = check_stereo_file(name))
        debug_printf("%s is stereo\n", name);
    if (fn_1d2a0() != get_frequency_file(name))
        debug_printf("%s not the same frequency\n", name);
    return i;
}

int check_sound_fx(int file)
{
    int i;

    i = check_snd_buff(file);
    if (i == -1)
        return 0;
    return busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end);
}

int add_sound_fx(short file, unsigned char vol, unsigned char stereo)
{
    int i;

    if (file < 0 || file >= max_snd_info_ptr)
        return 0xbc4;
    if (!check_free_fx())
        return 0;
    i = check_snd_buff(file);
    if (i != -1) {
        snd_info_ptr[file].n++;
        if (stereo) {
            if (!busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end)) {
                add_fx2(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol, snd_info_ptr[file].stereo);
                return 0;
            }
            if (vol > get_vol_fx2(snd_buff_ptr[i].start))
                set_vol_fx2(snd_buff_ptr[i].start, vol);
            return 0;
        }
        add_fx2(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol, snd_info_ptr[file].stereo);
        return 0;
    }
    i = get_free_snd_buff();
    if (i != -1) {
        snd_info_ptr[file].n++;
        snd_buff_ptr[i].avail = 0;
        snd_buff_ptr[i].file = file;
        if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[file], &dummy_, &snd_buff_ptr[i].end))) {
            snd_info_ptr[file].n--;
            snd_buff_ptr[i].avail = 1;
            snd_buff_ptr[i].file = -1;
            return 0x7d0;
        }
        if (stereo && busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end)) {
            if (vol > get_vol_fx2(snd_buff_ptr[i].start))
                set_vol_fx2(snd_buff_ptr[i].start, vol);
            return 0;
        }
        add_fx2(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol, snd_info_ptr[file].stereo);
        return 0;
    }
    i = get_infreq_snd_buff();
    if (i == -1)
        return 0;
    snd_info_ptr[file].n++;
    snd_buff_ptr[i].avail = 0;
    snd_buff_ptr[i].file = file;
    free(snd_buff_ptr[i].start);
    if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[file], &dummy_, &snd_buff_ptr[i].end))) {
        snd_info_ptr[file].n--;
        snd_buff_ptr[i].avail = 1;
        snd_buff_ptr[i].file = -1;
        return 0x7d0;
    }
    add_fx2(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol, snd_info_ptr[file].stereo);
    return 0;
}

extern void add_stereo_fx(char *start, char *end, unsigned char vol, unsigned char stereo,
                          unsigned char x, unsigned char y);   /* 0x1cc9a, dma6.c */

/* The stereo variant of add_sound_fx: same three paths, but its add call is add_stereo_fx (0x1eb87)
   with two extra byte arguments, and its second parameter is tested for the busy/volume arm
   (`cmp byte ptr [esp + 4],0` at 0x1ea06 and 0x1eb15). It is never called from RRR.EXE, and the
   bytes leave one question open: the frame is `push esi; sub esp,0xc` with the byte parameters
   spilled at [esp], [esp+4] and [esp+8], it returns `ret 4` (one stack parameter, at [esp+0x10]),
   yet 0x1ea56 reads a sixth byte argument from [esp+0x14] - the slot the return address occupies -
   and pushes it. SPECULATIVE: the source declares six parameters and the caller pushes one, which
   the `ret 4` fits and the read does not; this is dead code in RRR, so no caller in RRR can say
   which it is. The six-parameter spelling below is what WCC needs for the two pushed arguments; it
   gives `ret 8`, which is the difference left in src/nearmiss.txt. */
int add_stereo_sound_fx(short file, unsigned char vol, unsigned char stereo, unsigned char fourth,
                        unsigned char fifth)
{
    int i;

    if (file < 0 || file >= max_snd_info_ptr)
        return 0xbc4;
    if (!check_free_fx())
        return 0;
    i = check_snd_buff(file);
    if (i != -1) {
        snd_info_ptr[file].n++;
        if (stereo && busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end)) {
            if (vol > get_vol_fx2(snd_buff_ptr[i].start))
                set_vol_fx2(snd_buff_ptr[i].start, vol);
            return 0;
        }
        add_stereo_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                      snd_info_ptr[file].stereo, fourth, fifth);
        return 0;
    }
    i = get_free_snd_buff();
    if (i != -1) {
        snd_info_ptr[file].n++;
        snd_buff_ptr[i].avail = 0;
        snd_buff_ptr[i].file = file;
        if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[file], &dummy_, &snd_buff_ptr[i].end))) {
            snd_info_ptr[file].n--;
            snd_buff_ptr[i].avail = 1;
            snd_buff_ptr[i].file = -1;
            return 0x7d0;
        }
        if (stereo && busy_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end)) {
            if (vol > get_vol_fx2(snd_buff_ptr[i].start))
                set_vol_fx2(snd_buff_ptr[i].start, vol);
            return 0;
        }
        add_stereo_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                      snd_info_ptr[file].stereo, fourth, fifth);
        return 0;
    }
    i = get_infreq_snd_buff();
    if (i == -1)
        return 0;
    snd_info_ptr[file].n++;
    snd_buff_ptr[i].avail = 0;
    snd_buff_ptr[i].file = file;
    free(snd_buff_ptr[i].start);
    if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[file], &dummy_, &snd_buff_ptr[i].end))) {
        snd_info_ptr[file].n--;
        snd_buff_ptr[i].avail = 1;
        snd_buff_ptr[i].file = -1;
        return 0x7d0;
    }
    add_stereo_fx(snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                  snd_info_ptr[file].stereo, fourth, fifth);
    return 0;
}

extern int track_busyp(void);                     /* 0x1cd3f, dma6.c */
extern void add_track_fx(int track, char *start, char *end, unsigned char vol, unsigned char stereo,
                         int x, int y);           /* 0x1cd62, dma6.c */

/* The only one of the twelve that RRR's own code calls: 0x103c5 from src/main.c:198, which calls it
   sndbuf_play today; src/rrr.h and src/main.c now use REKEN's name, and the call site's
   `(unsigned char)vol` cast is what pins the third parameter to a byte type.
   CONFIRMED from 0x1ec03-0x1ef0c: EAX = track, EDX = the snd_info index, BL = a char volume
   (`mov cl,bl` at 0x1ec0c, `movzx ecx,bl` 0x1ecb7, `movzx ecx,cl` 0x1ed91/0x1ef1b); track is checked
   0..num_tracks INCLUSIVE (`cmp eax,[num_tracks]; jle` at 0x1ec12/0x1ec18, the error names
   `track %d is outside bounds (%d max)` at line 0x1a4 = 420) while the sound index is checked
   0..max_snd_info_ptr EXCLUSIVE (line 0x1a8 = 424); both arms share one rc_error call (0x1ec64
   `jmp 0x1ec30`), one `mov eax,0xbc4` and one return, so the second `return 0xbc4` in the C below is
   the merged one; track_busyp (0x1cd3f) gates everything and its true case returns straight to the
   epilogue. add_track_fx (0x1cd62) gets (track, start, end, vol, snd_info[idx].stereo movzx'd,
   0xff, 0xff) - the two 0xff pushes at 0x1ec96/0x1eca4 and 0x1ef01/0x1ef0b - and the third argument
   of the debugmsg arms prints snd_buff_ptr[i].end under `%s`/`%d` labels the source got wrong
   ('add track %d (buff%d) %s , size %d \n', 0x1edb8 and 0x1ef47).
   CONFIRMED: the least-used path frees the old sample only after checking the slot's file field -
   and the check is against the field AFTER the new index was stored (0x1ee0a stores, 0x1ee14
   `cmp dword ptr [ebx+eax+8],-1; jne`), so `assert : %s(%d) : snd ptr illegal` (line 0x1d8 = 472)
   cannot fire here; the old index is read first and saved (0x1ede5/0x1ee19 `mov [esp],ebx`) for the
   `%d freeing %s` line. get_infreq_snd_buff returning -1 goes to 'assert : %s(%d) :
   get_infreq_snd_buf failed' (line 0x1ec = 492) and then returns 0.
   This function is NOT yet byte-identical (src/nearmiss.txt); the C below is the first draft. */
int play_sound_fx(int track, int sample, unsigned char vol)
{
    int i;

    if (track < 0 || track > num_tracks) {
        rc_error(" %s(%d) : track %d is outside bounds (%d max)\n", "sndbuf.c", 420,
                 track, num_tracks);
        return 0xbc4;
    }
    if (sample < 0 || sample >= max_snd_info_ptr) {
        rc_error(" %s(%d) : sound index %d is outside bounds (%d max)\n", "sndbuf.c", 424,
                 sample, max_snd_info_ptr);
        return 0xbc4;
    }
    if (track_busyp())
        return 0;
    i = check_snd_buff(sample);
    if (i != -1) {
        snd_info_ptr[sample].n++;
        add_track_fx(track, snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                     snd_info_ptr[sample].stereo, 0xff, 0xff);
        return 0;
    }
    debugmsg("play sound fx\n");
    i = get_free_snd_buff();
    if (i != -1) {
        snd_info_ptr[sample].n++;
        snd_buff_ptr[i].avail = 0;
        snd_buff_ptr[i].file = sample;
        if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[sample], &dummy_, &snd_buff_ptr[i].end))) {
            debugmsg("load wave file failed\n");
            snd_info_ptr[sample].n--;
            snd_buff_ptr[i].avail = 1;
            snd_buff_ptr[i].file = -1;
            return 0x7d0;
        }
        add_track_fx(track, snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                     snd_info_ptr[sample].stereo, 0xff, 0xff);
        debugmsg("1:add track %d (buff%d) %s , size %d \n", track, i,
                 snd_info_ptr[sample].name, snd_buff_ptr[i].end);
        return 0;
    }
    i = get_infreq_snd_buff();
    if (i != -1) {
        int old = snd_buff_ptr[i].file;
        snd_info_ptr[sample].n++;
        snd_buff_ptr[i].avail = 0;
        snd_buff_ptr[i].file = sample;
        if (snd_buff_ptr[i].file == -1)
            rc_error(" assert : %s(%d) : snd ptr illegal", "sndbuf.c", 0x1d8);
        debugmsg("%d freeing %s\n", old, snd_info_ptr[old].name);
        free(snd_buff_ptr[i].start);
        debugmsg("loading %s\n", snd_info_ptr[sample].name);
        if (!(snd_buff_ptr[i].start = load_wave_file(&snd_info_ptr[sample], &dummy_, &snd_buff_ptr[i].end))) {
            debugmsg("null returned on %s\n", snd_info_ptr[sample].name);
            snd_info_ptr[sample].n--;
            snd_buff_ptr[i].avail = 1;
            snd_buff_ptr[i].file = -1;
            return 0x7d0;
        }
        debugmsg("Do add track NOW\n");
        add_track_fx(track, snd_buff_ptr[i].start, snd_buff_ptr[i].end, vol,
                     snd_info_ptr[sample].stereo, 0xff, 0xff);
        debugmsg("2:add track %d (buff%d) %s , size %d \n", track, i,
                 snd_info_ptr[sample].name, snd_buff_ptr[i].end);
        return 0;
    }
    /* the strings of this module sit in the game's data object in source-use order (their CONST is
       byte-identical at 0x51ef8), and get_infreq_snd_buf failed's is the LAST of them: the error arm
       at 0x1ef4c is reached by the `je` at 0x1edd6, past the whole body. Writing this arm as an else
       branch, last, is what puts the string there. */
    rc_error("assert : %s(%d) : get_infreq_snd_buf failed", "sndbuf.c", 0x1ec);
    return 0;
}

/* 0x1ef6d. The other half of flush_snd_buffs: slots in use get their sample freed and go back to the
   free pool (avail = 1, file = -1). It returns 0 - `xor eax,eax` at 0x1efaf, the two bytes that a
   void spelling loses. */
int free_all_snds(void)
{
    int i;

    for (i = 0; i < max_snd_buff_ptr; i++) {
        if (!snd_buff_ptr[i].avail) {
            free(snd_buff_ptr[i].start);
            snd_buff_ptr[i].file = -1;
            snd_buff_ptr[i].avail = 1;
        }
    }
    return 0;
}
