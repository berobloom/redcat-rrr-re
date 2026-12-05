/* tracker.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\tracker.c): starting a MOD tune.
   rrr_libmap.tsv's `soundlib` rows for this module in RRR.EXE: play_mod_v2 0x3a2fa-0x3a406 (268 B)
   and play_mod 0x3a406-0x3a511 (267 B); both byte-equal REKEN's copy (evidence reken). Those are the
   only two rows: REKEN's debug info also lists end_all_ (1:0x21099) and stop_mod_ (1:0x212b5) in this
   module, but RRR's code at 0x3a2ab-0x3a2f5 and 0x3a511-0x3a56d is `unknown`/`clib`/`startup` in
   rrr_libmap.tsv, so those two functions are not in RRR.EXE and are not in this file.
   REKEN writes every function name with a trailing `_`: Watcom register calls, arguments in
   EAX, EDX, EBX, ECX (MATCHING.md section 2). The two functions are the same body with two
   differences the bytes fix: play_mod_v2 adds its second parameter to the buffer size before
   register_mod (0x3a3de `add edx,ebx`, with the value kept in EBX from entry, 0x3a2fd `mov ebx,edx`)
   and play_mod does not; and their MONO/STEREO format strings are separate copies in CONST
   (0x54f23/0x54f47 for v2, 0x54fa0/0x54fc4 for v1 - byte-identical text, not merged) while the other
   three strings are shared (0x54f0c, 0x54f6e, 0x54f89 - both functions push those).
   Globals: REKEN's names. `_song` 2:0x12b04 and `_opened` 2:0x12b08 are this module's two dwords,
   adjacent here as there: 0x6c374 holds what mod_read_song returned (stored at 0x3a31e/0x3a429 and
   re-read for mod_play_song at 0x3a3af/0x3a4bb) and 0x6c378 is set to 1 next to it
   (0x3a33a/0x3a446). `_mod_stereo` (audio.c, 2:0x7312, 2 bytes) is 0x60442 here: the data run maps
   through audio.c's own _opened at 2:0x7310 -> RRR 0x60440 (write that address search in
   research/discoveries.md if it is ever needed), and the module reads it as a word
   (`cmp word [0x60442],0`) and as a byte (`movzx ecx,byte [0x60442]` for register_mod's 4th argument).
   rwm_sb_init_ok 0x5ff70 is easy.c's (src/lib/easy.c). The two 12-byte `unknown` rows 0x1d2a0-0x1d2ac
   and 0x2a23b-0x2a247 are get/set pairs (`mov eax,[g]; ret` + `mov [g],eax; ret`); 0x2a23b reads
   0x844ec = audio.c's _buffer (2:0x2b528, STRONGLY SUPPORTED), and 0x1d2a0 reads 0x5fe99, the value
   its setter 0x1d2a6 stores from its 4th argument (11025, src/main.c:274) - so it is the output
   sampling rate (SPECULATIVE name: the pair stays a placeholder). */

extern int    rwm_sb_init_ok;   /* 0x5ff70, easy.c */
extern void  *song;             /* 0x6c374, REKEN's tracker.c _song */
extern int    opened;           /* 0x6c378, REKEN's tracker.c _opened */
extern short  mod_stereo;       /* 0x60442, REKEN's audio.c _mod_stereo */

extern void *mod_read_song(char *name, int load);   /* 0x3be5c, read.c; its own code tests BX (0x3be8d) */
extern int   fn_1d2a0(void);                       /* 0x1d2a0, the rate getter */
extern void  mod_init_player(int freq);             /* 0x2b52b, player.c */
extern void  mod_play_song(void *s, int speed);     /* 0x2b70f, player.c */
extern int   mod_get_snd_buffer_size(void);         /* 0x2b6fa, player.c */
/* CONFIRMED (probe .work/pi/probe/ecx/Q5.C): a plain prototype makes WCC treat EDX as clobbered by a
   register call, and `modify exact [eax]` is what lets the buffer size stay in EDX across this one
   (0x3a4ca `mov edx,eax`, 0x3a4dd/0x3a3d1 `add edx,edx` after the call) - the same shape src/rrr.h
   uses for the getter's twin 0x1d2a6. */
#pragma aux fn_2a23b modify exact [eax];
extern void *fn_2a23b(void);                        /* 0x2a23b, audio.c's buffer getter */
extern void  register_mod(void *buf, int size, unsigned char track, unsigned char stereo);  /* 0x1cc00, dma6.c */
extern void  mod_poll_song(int n);                  /* 0x2b6b8, player.c */
void debug_printf(char *fmt, ...);                  /* 0x1f063, WINLIB rctools.c (debugmsg in REKEN) */

/* differs: 11 rows, all register homes (see src/nearmiss.txt). CONFIRMED by the bytes: the second
   parameter is `int`, not `short` - the game copies it raw (`mov ebx,edx` 0x3a2fd, no movsx) and adds
   it to the buffer size after the size has been printed (0x3a3de `add edx,ebx`); its home is EBX and
   the 50 passed to mod_play_song is ECX (a local, not a literal: 0x3a2ff `mov ecx,0x32` at entry, read
   back as `mov edx,ecx` 0x3a3ad), and the buffer size lives in EDX (0x3a3c0 `mov edx,eax`,
   0x3a3d1 `add edx,edx`). Tried and no better than 11 rows (44 variants, .work/pi/play_mod_v2
   v.py..v5.py): `short`/`int`/`void *`/`char` parameter types; an `int off = extra;` local in each of
   five declaration positions, plus `short`/`unsigned` versions of it; six orders of the five locals;
   `void *buf`/`int size` first and last, `unsigned`/`long` size, `char *buf`; the size/buffer
   assignments swapped (22 rows) and the getter taking the size in EDX (22 rows); `size *= 2`,
   `size = size * 2`, `size <<= 1`, `if (mod_stereo != 0)`, `(unsigned char)mod_stereo` at the call;
   `short`/`char`/`int` load and a literal 1 at the call; a K&R `extern void *mod_read_song();`;
   `#pragma aux ... modify exact [eax]` on mod_get_snd_buffer_size, mod_play_song, fn_1d2a0,
   mod_poll_song and all of them together. `int extra` + `size += extra;` and the same with an
   `int off = extra;` local tie at 11 rows; the shorter one is in the file. */
long play_mod_v2(char *name, int extra)
{
    int speed = 50;
    short load = 1;
    void *buf;
    int size;

    if (!rwm_sb_init_ok)
        return 0;
    song = mod_read_song(name, load);
    if (!song)
        return 1000;
    debug_printf("mod player init start\n");
    opened = 1;
    if (!mod_stereo) {
        mod_init_player(fn_1d2a0() / 2);
        debug_printf("MOD MONO :mod player frequency: %d\n", fn_1d2a0() / 2);
    } else {
        mod_init_player(fn_1d2a0() / 2);
        debug_printf("MOD STEREO : mod player frequency: %d\n", fn_1d2a0());
    }
    debug_printf("init mod player succeeded\n");
    mod_play_song(song, speed);
    size = mod_get_snd_buffer_size();
    buf = fn_2a23b();
    if (mod_stereo)
        size *= 2;
    debug_printf("Play BUffer size = %d\n", size);
    size += extra;
    register_mod(buf, size, 64, mod_stereo);
    mod_poll_song(1);
    return 0;
}

/* differs: 6 rows, first draft and no variant run for this one yet (see src/nearmiss.txt): the
   prologue (`push ebx/ecx/edx/esi`), both mono/stereo arms (the rate is halved for mod_init_player in
   both - 0x3a45d, 0x3a470 - but passed raw to the STEREO message, 0x3a499), the `if (mod_stereo)
   size *= 2;` test and the tail are byte-identical; what is left is the same register-home and
   constant-fold pair as play_mod_v2's (ours: `mov ebx,0x32` where the game has `mov ecx,0x32` and
   `mov edx,ecx`; one `mov edx,1` where the game has `mov edx,1` + `movsx edx,dx`; `mov ebx,eax` +
   `lea edx,[ebx+ebx]` where the game keeps the size in EDX and does `add edx,edx`).
   play_mod is the same body without the `+= extra` step; its locals are named apart from
   play_mod_v2's so each statement of the two copies stays textually distinct (vbatch edits one of
   them) - names do not show in the bytes. */
long play_mod(char *name)
{
    int speed1 = 50;
    short load1 = 1;
    void *buf1;
    int size1;

    if (!rwm_sb_init_ok)
        return 0;
    song = mod_read_song(name, load1);
    if (!song)
        return 1000;
    debug_printf("mod player init start\n");
    opened = 1;
    if (!mod_stereo) {
        mod_init_player(fn_1d2a0() / 2);
        debug_printf("MOD MONO :mod player frequency: %d\n", fn_1d2a0() / 2);
    } else {
        mod_init_player(fn_1d2a0() / 2);
        debug_printf("MOD STEREO : mod player frequency: %d\n", fn_1d2a0());
    }
    debug_printf("init mod player succeeded\n");
    mod_play_song(song, speed1);
    size1 = mod_get_snd_buffer_size();
    buf1 = fn_2a23b();
    if (mod_stereo)
        size1 *= 2;
    debug_printf("Play BUffer size = %d\n", size1);
    register_mod(buf1, size1, 64, mod_stereo);
    mod_poll_song(1);
    return 0;
}

extern void release_song(void *s);    /* 0x3bd28, SOUNDLIB read.c */
extern void close_audio(void);        /* 0x2a6a2, SOUNDLIB audio.c */

/* 0x3a511. stop_mod (CONFIRMED: RKLEUR's and topo's tracker.c `stop_mod_`, 24 bytes byte-identical).
   Its early return jumps to play_mod's `ret` (0x3a518 `je 0x3a510`) and its last call is a `jmp`, so
   it is in this object. */
void stop_mod(void)
{
    if (opened) {
        release_song(song);
        close_audio();
    }
}
