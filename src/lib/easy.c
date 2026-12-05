/* easy.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\easy.c): the one-call interface to the
   sound driver. Only one function of this module is byte-identical to REKEN's copy in RRR.EXE:
   fast_snd_exit 0x20cdf-0x20cf0, the module's only `soundlib` row in rrr_libmap.tsv. REKEN's debug
   info writes `fast_snd_exit_`; the trailing `_` is WCC's register-call decoration, so the C name has
   none. fast_snd_init 0x20b80-0x20cdf (351 B) differs from REKEN's but equals Kleurboek's RKLEUR.EXE
   and Stedentocht's topo.exe fast_snd_init_ byte for byte (2026-12-05, research/discoveries.md
   "Sibling Davilex titles"); it is written below.
   exit_snd (0x1e3aa, SOUNDLIB dma6.c: outp 0xd0 to the DSP, MASK_IRQ7, exit_irq7) is unwritten and
   stays extern; its call fixup agrees with the game's by name. */

/* STRONGLY SUPPORTED (name and which global): REKEN's debug info gives easy.c three adjacent dwords,
   _rwm_sb_init_ok 2:0x6f30, _set_volume_allowedp 2:0x6f34, _keep_mod_playing 2:0x6f38 (REKEN's data
   object base 0x40000, so REKEN's fast_snd_exit tests 0x46f30 = segment 2 offset 0x6f30). RRR.EXE has
   the same three adjacent dwords in the same order at 0x5ff70 (set to 1 by fast_snd_init at 0x20cca, tested
   here and read by smacker.c's buffer_play_smack_sound_xy at 0x22593) and 0x5ff74 (tested only by fast_snd_init at 0x20c54);
   0x5ff78 has no reference in the decoded C range. */
extern int rwm_sb_init_ok;   /* 0x5ff70, REKEN's _rwm_sb_init_ok */
extern int set_volume_allowedp;   /* 0x5ff74, REKEN's _set_volume_allowedp */
extern int num_tracks;       /* 0x5fe67, REKEN's dma6.c _max_tracks (src's num_tracks) */

typedef struct { char b[0x2c]; } wave_info;   /* the 44-byte WAV header (dma6.c) */

extern void rc_error(char *fmt, ...);                       /* 0x1be78, WINLIB rctools.c */
extern void debugmsg(const char *fmt, ...);                 /* 0x1f063, WINLIB rctools.c */
extern int  init_buffer_snd_system(int nbuffs, int nsounds);   /* 0x1e3c5, sndbuf.c */
extern short claim_snd_file(char *name);                    /* 0x1e65c, sndbuf.c: the result is movsx'd (0x20bec) */
extern short get_wave_info_file(char *name, wave_info *wi);  /* 0x1da00, dma6.c: tested as a word (0x20c39) */
extern int  init_snd(wave_info *wi);                        /* 0x1e2c2, dma6.c */
extern int  mixer_master_volume(unsigned char vol);         /* 0x1d329, dma6.c */
extern int  mixer_voice_volume(unsigned char vol);          /* 0x1d2ac */
extern int  mixer_midi_volume(unsigned char vol);           /* 0x1d3a6 */
extern int  mixer_cd_volume(unsigned char vol);             /* 0x1d4a0 */
extern int  mixer_line_volume(unsigned char vol);           /* 0x1d423 */
extern void __pascal WAITMILLISEC(int ms);                  /* 0x26beb, WINLIB beep.c */

extern void exit_snd(void);  /* 0x1e3aa, SOUNDLIB dma6.c */

/* CONFIRMED (probe .work/pi/probe/void + vbatch .work/pi/fast_snd_exit/v.py, 2026-11-30): the return
   type is `int` and the `return 0;` is real source - the same body as `void fast_snd_exit(void)`
   drops the game's `xor eax,eax` at 0x20ced (2 rows). */

/* 0x20b80. fast_snd_init (CONFIRMED: RKLEUR's and topo's easy.c `fast_snd_init_`, 351 bytes
   byte-identical). A register call with a fifth, stacked parameter (`ret 4`): sets up the sound
   buffers, claims every named file (ids[i] gets the handle; a failure returns 0xbb8, like the buffer
   setup's), reads the wave info of file `sample`, and - only when set_volume_allowedp - mutes the
   mixers, starts the driver with that wave's format and fades master and voice in steps of 0x33. */
int fast_snd_init(int nbuffs, int n, int *ids, char **names, int sample)
{
    wave_info wi;
    int i;
    unsigned char v;
    int r;

    if (num_tracks < 0 || num_tracks > 8)
        rc_error(" %s(%d) : number of tracks is illegal %d [0..8]\n", "easy.c", 26, num_tracks);
    if (init_buffer_snd_system(nbuffs, n))
        return 0xbb8;
    for (i = 0; i < n; i++) {
        if (names[i]) {
            ids[i] = claim_snd_file(names[i]);
            if (ids[i] == -1)
                return 0xbb8;
        }
    }
    if (sample < 0 || sample >= n)
        rc_error(" %s(%d) : init sample (%d) number out of bounds (%d)\n", "easy.c", 47, sample, n);
    if (get_wave_info_file(names[sample], &wi))
        rc_error(" %s(%d) : wave info file [%s] not found\n", "easy.c", 50, names[sample]);
    if (set_volume_allowedp) {
        mixer_master_volume(0);
        mixer_voice_volume(0);
        mixer_midi_volume(0);
        mixer_cd_volume(0);
        mixer_line_volume(0);
        if ((r = init_snd(&wi)) != 0) {
            debugmsg("init_snd error %d\n", r);
            return r;
        }
        for (v = 0; v < 0xdd; v += 0x33) {
            mixer_master_volume(v);
            mixer_voice_volume(v);
            WAITMILLISEC(100);
        }
    }
    rwm_sb_init_ok = 1;
    return 0;
}

int fast_snd_exit(void)
{
    if (rwm_sb_init_ok)
        exit_snd();
    return 0;
}
