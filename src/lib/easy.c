/* easy.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\easy.c): the one-call interface to the
   sound driver. Only one function of this module is byte-identical to REKEN's copy in RRR.EXE:
   fast_snd_exit 0x20cdf-0x20cf0, the module's only `soundlib` row in rrr_libmap.tsv. REKEN's debug
   info writes `fast_snd_exit_`; the trailing `_` is WCC's register-call decoration, so the C name has
   none. The rest of easy.c in RRR.EXE is RRR's own variant - row "davilex-diff" 0x20b80-0x20cdf
   (names.txt `fast_snd_init`, 351 B, five arguments, last on the stack, its string "number of tracks is
   illegal") - out of scope for Q7; REKEN has fast_snd_init_ there instead.
   exit_snd (0x1e3aa, SOUNDLIB dma6.c: outp 0xd0 to the DSP, MASK_IRQ7, exit_irq7) is unwritten and
   stays extern; its call fixup agrees with the game's by name. */

/* STRONGLY SUPPORTED (name and which global): REKEN's debug info gives easy.c three adjacent dwords,
   _rwm_sb_init_ok 2:0x6f30, _set_volume_allowedp 2:0x6f34, _keep_mod_playing 2:0x6f38 (REKEN's data
   object base 0x40000, so REKEN's fast_snd_exit tests 0x46f30 = segment 2 offset 0x6f30). RRR.EXE has
   the same three adjacent dwords in the same order at 0x5ff70 (set to 1 by fast_snd_init at 0x20cca, tested
   here and read by smacker.c's buffer_play_smack_sound_xy at 0x22593) and 0x5ff74 (tested only by fast_snd_init at 0x20c54);
   0x5ff78 has no reference in the decoded C range. */
extern int rwm_sb_init_ok;   /* 0x5ff70, REKEN's _rwm_sb_init_ok */

extern void exit_snd(void);  /* 0x1e3aa, SOUNDLIB dma6.c */

/* CONFIRMED (probe .work/pi/probe/void + vbatch .work/pi/fast_snd_exit/v.py, 2026-11-30): the return
   type is `int` and the `return 0;` is real source - the same body as `void fast_snd_exit(void)`
   drops the game's `xor eax,eax` at 0x20ced (2 rows). */

int fast_snd_exit(void)
{
    if (rwm_sb_init_ok)
        exit_snd();
    return 0;
}
