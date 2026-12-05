/* src/lib/smacker.c - WINLIB smacker.c (RKLEUR's debug info: C:\PROTMOD\WINLIB\mgl2\fg2\smacker.c):
   the Davilex wrapper around RAD's Smacker player (SMACKOPEN and the rest, rrr_names.txt 0x2ecb0-).
   RRR.EXE's 0x2198f-0x22ab5, in RKLEUR's order: set_radmalloc_, RADMALLOC, RADFREE, the cdecl file
   callbacks radopen/radread/radseekbegin/radseekcur/radseekend/radclose, init_smack_,
   disable_smack_, enable_smack_, buffer_play_smack_, get_buffer_play_smack_, set_smack_remap_,
   open_smack_, close_smack_, get_smack_max_frames_, get_smack_framecount_, and the
   buffer_play_smack_* players. RKLEUR's copy has the same bytes apart from fixups.

   CONFIRMED: the names of the functions and globals (RKLEUR). The module's _DATA (0x6004c, 0x20
   bytes) has RKLEUR's order and is defined here; its BSS (black_pal, local_smk_ptr, smk_fp) stays
   extern. RAD's own functions are upper-case __pascal (SMACKOPEN pushes the name first, `ret 0xc`).
   Status 2026-12-05: 24 of 24 MATCH, CONST (840 B) and _DATA (32 B) identical. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long u32;

/* The part of RAD's Smack structure the wrapper reads (offsets from its code). */
typedef struct {
    u32  Version;
    u32  Width;           /* +0x04 */
    u32  Height;          /* +0x08 */
    u32  Frames;          /* +0x0c */
    u32  f10[22];
    u32  NewPalette;      /* +0x68 */
    unsigned char Palette[772];  /* +0x6c */
    u32  PalType;         /* +0x370 */
    u32  LastRectx;       /* +0x374 */
    u32  LastRecty;       /* +0x378 */
    u32  LastRectw;       /* +0x37c */
    u32  LastRecth;       /* +0x380 */
} Smack;

extern Smack * __pascal SMACKOPEN(char *name, u32 flags, u32 extrabuf);     /* 0x308e0 */
extern void __pascal SMACKCOLORREMAP(Smack *smk, void *pal, u32 n, u32 type);  /* 0x2f35c */
extern void __pascal SMACKTOBUFFER(Smack *smk, u32 left, u32 top, u32 pitch, u32 height,
                                   void *buf, u32 flags);                     /* 0x2f6e0 */
extern u32  __pascal SMACKTOBUFFERRECT(Smack *smk, u32 color);               /* 0x2ef70 */
extern u32  __pascal SMACKDOFRAME(Smack *smk);                                /* 0x30170 */
extern void __pascal SMACKNEXTFRAME(Smack *smk);                              /* 0x2fea0 */
extern u32  __pascal SMACKWAIT(Smack *smk);                                   /* 0x2ed30 */
extern void __pascal SMACKCLOSE(Smack *smk);                                  /* 0x30550 */

extern void rc_error(char *fmt, ...);                         /* 0x1be78 */
extern void debugmsg(char *fmt, ...);                         /* 0x1f063 */
extern FILE *xvga_src_fopen(char *name);                      /* 0x22c71, fileio.c */
extern short xvga_src_fseek(FILE *fp, long offset, short whence);  /* 0x22b58 */
extern void xvga_src_fclose(FILE *fp);                        /* 0x22e32 */
extern void xvga_set_palette(unsigned char *rgb, int n, int colour);  /* 0x23290, rcpcx.c */
extern void __cdecl fg_vbpaste(int x1, int x2, int y1, int y2, int x, int y);  /* 0x26ef4 */
extern int  __pascal KEYISPRESSED(short key);                 /* 0x26a9e, int9v2.c */
extern void set_bk_mouse(void);                               /* 0x29790, mouse.c */
extern void get_bk_mouse(void);                               /* 0x297c1, mouse.c */
extern int  mouse_on;                                         /* 0x80cf8 */
extern unsigned char palette[768];                            /* 0x7fd38, rcpcx.c xvga_lib_pal */
extern int  rwm_sb_init_ok;                                   /* 0x5ff70 */
extern int  play_track(int track, int sample, int vol);       /* 0x10350, the game's */
extern int  get_track_fx_progress(int track, int scale);      /* 0x1ce2b, the game's */
extern int  __cdecl fg_getmode(void);                         /* 0x31dd9, Fastgraph */
extern int  __cdecl fg_setmode(int mode);                     /* 0x28ac1, Fastgraph */
extern void __cdecl fg_mousefin(void);                        /* 0x28a88, Fastgraph */
extern int  disable_vb(void);                                 /* 0x1f579, rctools.c */
extern int  enable_vb(void);                                  /* 0x1f5a0, rctools.c */
extern void xvga_clear_screen(int colour);                    /* 0x1f329, rctools.c */
extern void xvga_do_screen_update(void);                      /* 0x1f604, rctools.c */
extern int  check_mouse_installed(void);                      /* 0x29a02, mouse.c */
extern void __pascal INIT_MOUSE_SYSTEM(void);                 /* 0x29a08, mouse.c */

/* smacker.c's _DATA, 0x6004c-0x6006c (RKLEUR 2:0x08198, 0x20 bytes, same order). */
int   radmalloc_old = 0;          /* 0x6004c */
int   init_smacker_ok = 0;        /* 0x60050 */
int   smack_disabled = 0;         /* 0x60054 */
FILE *temp_fp = NULL;             /* 0x60058 */
int   smk_open_ok = 0;            /* 0x6005c: a file is open for the RAD callbacks */
int   smack_frame = 0;            /* 0x60060 */
int   smack_open_ok = 0;          /* 0x60064: open_smack_'s file */
int   smack_remap_toggle = 0;     /* 0x60068 */

extern unsigned char black_pal[768];  /* 0x7f988 */
extern Smack *local_smk_ptr;          /* 0x7fc88 */
extern FILE *smk_fp;                  /* 0x7fc8c */

/* 0x2198f */
void set_radmalloc(int old)
{
    radmalloc_old = old;
}

/* 0x21995. RAD's allocator hook. The old path's check is radmal.i's line 69 (an included file). */
void * __pascal RADMALLOC(int size)
{
    void *p;

    if (!size)
        return NULL;
    debugmsg("%d bytes alloc\n", size);
    if (radmalloc_old) {
        p = (size != -1) ? malloc(size) : NULL;
    } else {
        if (size <= 0) {
            debugmsg("smaller 0\n");
            return NULL;
        }
        p = malloc(size);
        if (p)
            debugmsg("success\n");
        else
            debugmsg("failure\n");
        return p;
    }
    if (!p)
        rc_error(" %s(%d) : not enough memory, start op met /NOSMACK of /MINIMUM.\n", "radmal.i", 69);
    return p;
}

/* 0x21a26 */
void __pascal RADFREE(void *p)
{
    free(p);
}

/* 0x21a32. The file callbacks RAD's player calls, cdecl. */
u32 __cdecl radopen(char *name)
{
    FILE *f;

    if ((f = xvga_src_fopen(name)) == NULL) {
        smk_open_ok = 0;
        temp_fp = NULL;
        return (u32)-1;
    }
    smk_open_ok = 1;
    temp_fp = f;
    smk_fp = f;
    return f->_handle;
}

/* 0x21a67. The message has no file or line. */
u32 __cdecl radread(u32 handle, void *buf, u32 unused, u32 size, u32 *amt)
{
    if (!smk_open_ok)
        rc_error(" %s(%d) : smacker file not open yet");
    fread(buf, size, 1, smk_fp);
    *amt = size;
    return size;
}

/* 0x21aa4 */
int __cdecl radseekbegin(u32 handle, long offset)
{
    return xvga_src_fseek(smk_fp, offset, SEEK_SET);
}

/* 0x21ab2 */
int __cdecl radseekcur(u32 handle, long offset)
{
    return xvga_src_fseek(smk_fp, offset, SEEK_CUR);
}

/* 0x21ac9 */
int __cdecl radseekend(u32 handle, long offset)
{
    return xvga_src_fseek(smk_fp, offset, SEEK_END);
}

/* 0x21ad1 */
void __cdecl radclose(u32 handle)
{
    if (smk_open_ok) {
        xvga_src_fclose(temp_fp);
        temp_fp = NULL;
    }
    smk_open_ok = 0;
}

/* 0x21af9 */
void init_smack(void)
{
    init_smacker_ok = 1;
}

/* 0x21b04 */
void disable_smack(void)
{
    smack_disabled = 1;
}

/* 0x21b0f */
void enable_smack(void)
{
    smack_disabled = 0;
}

/* 0x21b1a. Plays a whole Smacker file into buf (flags: 1 no frame wait, 2 its own palette and no
   remap, 4 no display update). Enter, space or Esc stop it. Line 171 is the game's. */
void buffer_play_smack(char *buf, char *name, int flags)
{
    Smack *smk;
    u32 i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 171);
    if (smack_disabled)
        return;
    smk = SMACKOPEN(name, 0, 0);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, 0, 0, smk->Width, smk->Height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                if (!(flags & 4))
                    fg_vbpaste(smk->LastRectx, smk->LastRectx + smk->LastRectw - 1, smk->LastRecty,
                               smk->LastRecty + smk->LastRecth - 1, smk->LastRectx,
                               smk->LastRecty + smk->LastRecth - 1);
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            do {
                if (KEYISPRESSED(0x1c)) {
                    while (KEYISPRESSED(0x1c))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(0x39)) {
                    while (KEYISPRESSED(0x39))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(smk));
        }
    }
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
}

/* 0x21c9f. The same, hiding the mouse first; returns 1 for Enter or space, -1 for Esc, else 0.
   Line 245 is the game's. */
int get_buffer_play_smack(char *buf, char *name, int flags)
{
    int ret = 0;
    Smack *smk;
    u32 i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 245);
    if (smack_disabled)
        return 0;
    if (mouse_on)
        set_bk_mouse();
    smk = SMACKOPEN(name, 0, 0);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, 0, 0, smk->Width, smk->Height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                if (!(flags & 4))
                    fg_vbpaste(smk->LastRectx, smk->LastRectx + smk->LastRectw - 1, smk->LastRecty,
                               smk->LastRecty + smk->LastRecth - 1, smk->LastRectx,
                               smk->LastRecty + smk->LastRecth - 1);
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            do {
                if (KEYISPRESSED(0x1c)) {
                    while (KEYISPRESSED(0x1c))
                        ;
                    ret = 1;
                    goto stop;
                }
                if (KEYISPRESSED(0x39)) {
                    while (KEYISPRESSED(0x39))
                        ;
                    ret = 1;
                    goto stop;
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    ret = -1;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(smk));
        }
    }
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
    return ret;
}

/* 0x21e52 */
void set_smack_remap(int on)
{
    smack_remap_toggle = on;
}

/* 0x21e58. Opens a file for frame-by-frame playing; lines 324 and 327 are the game's. */
int open_smack(char *name)
{
    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 324);
    if (smack_open_ok)
        rc_error(" %s(%d) : please close other smack file first.", "smacker.c", 327);
    if ((local_smk_ptr = SMACKOPEN(name, 0, 0)) == NULL)
        return 1000;
    smack_open_ok = 1;
    if (smack_remap_toggle)
        SMACKCOLORREMAP(local_smk_ptr, palette, 255, 0);
    smack_frame = 0;
    return 0;
}

/* 0x21eee. Lines 344 and 347. */
void close_smack(void)
{
    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 344);
    if (!smack_open_ok)
        rc_error(" %s(%d) : smacke file not opened", "smacker.c", 347);
    SMACKCLOSE(local_smk_ptr);
    smack_open_ok = 0;
    smack_frame = 0;
}

/* 0x21f54. Lines 358 and 361. */
u32 get_smack_max_frames(void)
{
    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 358);
    if (!smack_open_ok)
        rc_error(" %s(%d) : smack file not opened", "smacker.c", 361);
    return local_smk_ptr->Frames;
}

/* 0x21f9d. Lines 370 and 373. */
int get_smack_framecount(void)
{
    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 370);
    if (!smack_open_ok)
        rc_error(" %s(%d) : smack file not opened", "smacker.c", 373);
    return smack_frame;
}

/* 0x21fe3. Up to n + 1 frames of open_smack_'s file into buf, going on from smack_frame. Lines
   385 and 391 are the game's. */
void buffer_play_smack_frames(char *buf, short flags, int n)
{
    int i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 385);
    if (smack_disabled)
        return;
    if (!smack_open_ok)
        rc_error(" %s(%d) : smack file not opened", "smacker.c", 391);
    memset(black_pal, 0, 768);
    if (mouse_on)
        set_bk_mouse();
    if (local_smk_ptr) {
        if (!smack_frame)
            SMACKTOBUFFER(local_smk_ptr, 0, 0, local_smk_ptr->Width, local_smk_ptr->Height, buf, 0);
        for (i = 0; i <= n && smack_frame + 1 < local_smk_ptr->Frames; i++) {
            SMACKDOFRAME(local_smk_ptr);
            if (local_smk_ptr->NewPalette && (flags & 2) && !smack_remap_toggle)
                xvga_set_palette(black_pal, 256, 0);
            while (SMACKTOBUFFERRECT(local_smk_ptr, 0))
                if (!(flags & 4))
                    fg_vbpaste(local_smk_ptr->LastRectx,
                               local_smk_ptr->LastRectx + local_smk_ptr->LastRectw - 1,
                               local_smk_ptr->LastRecty,
                               local_smk_ptr->LastRecty + local_smk_ptr->LastRecth - 1,
                               local_smk_ptr->LastRectx,
                               local_smk_ptr->LastRecty + local_smk_ptr->LastRecth - 1);
            if (local_smk_ptr->NewPalette) {
                if (!(flags & 2) || smack_remap_toggle)
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(local_smk_ptr->Palette, 256, 0);
            }
            if (smack_frame != local_smk_ptr->Frames)
                SMACKNEXTFRAME(local_smk_ptr);
            do {
                if (KEYISPRESSED(0x1c)) {
                    while (KEYISPRESSED(0x1c))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(0x39)) {
                    while (KEYISPRESSED(0x39))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(local_smk_ptr));
            smack_frame++;
        }
    }
stop:
    if (mouse_on)
        get_bk_mouse();
}

/* 0x221fb. A whole file into buf at (left, top) with the given pitch and height; flags 8 leaves
   Enter and space alone. Line 464 is the game's. */
void buffer_play_smack_xy(char *buf, u32 left, u32 top, u32 pitch, u32 height, char *name, int flags)
{
    Smack *smk;
    u32 i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 464);
    if (smack_disabled)
        return;
    if (mouse_on)
        set_bk_mouse();
    smk = SMACKOPEN(name, 0, -1);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, left, top, pitch, height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                if (!(flags & 4))
                    fg_vbpaste(smk->LastRectx, smk->LastRectx + smk->LastRectw - 1, smk->LastRecty,
                               smk->LastRecty + smk->LastRecth - 1, smk->LastRectx,
                               smk->LastRecty + smk->LastRecth - 1);
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            do {
                if (!(flags & 8)) {
                    if (KEYISPRESSED(0x1c)) {
                        while (KEYISPRESSED(0x1c))
                            ;
                        goto stop;
                    }
                    if (KEYISPRESSED(0x39)) {
                        while (KEYISPRESSED(0x39))
                            ;
                        goto stop;
                    }
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(smk));
        }
    } else
        debugmsg("error opening smacker %s\n", name);
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
}

/* 0x223b9. The same, returning 1 when disabled or the file does not open (then without closing or
   showing the mouse again), else 0. Line 535 is the game's. The error arm is an `else` placed before
   the `stop:` close: with an early `if (!smk) return` it is 11 rows, and with the close inside the
   `if (smk)` block WCC sizes the Enter key's `goto` short (1 row, 0x224fa is `e9`). */
int buffer_play_smack_xy2(char *buf, u32 left, u32 top, u32 pitch, u32 height, char *name, int flags)
{
    Smack *smk;
    u32 i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 535);
    if (smack_disabled)
        return 1;
    if (mouse_on)
        set_bk_mouse();
    smk = SMACKOPEN(name, 0, -1);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, left, top, pitch, height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                if (!(flags & 4))
                    fg_vbpaste(smk->LastRectx, smk->LastRectx + smk->LastRectw - 1, smk->LastRecty,
                               smk->LastRecty + smk->LastRecth - 1, smk->LastRectx,
                               smk->LastRecty + smk->LastRecth - 1);
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            do {
                if (!(flags & 8)) {
                    if (KEYISPRESSED(0x1c)) {
                        while (KEYISPRESSED(0x1c))
                            ;
                        goto stop;
                    }
                    if (KEYISPRESSED(0x39)) {
                        while (KEYISPRESSED(0x39))
                            ;
                        goto stop;
                    }
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(smk));
        }
    } else {
        debugmsg("error opening smacker %s\n", name);
        return 1;
    }
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
    return 0;
}

/* 0x22580. A whole file into buf, kept in step with sound track `track` (started with `sample` on
   the first frame): while the track's progress is ahead the frame waits for it (F2 0x3c skips the
   wait, F1 0x3b is a debug stop "doei"). Flags 8 plays without sound, 0x10 updates only 190 lines,
   0x20 switches to mode 0x13 for the film and back after. Line 618 is the game's. */
void buffer_play_smack_sound_xy(char *buf, u32 left, u32 top, u32 pitch, u32 height, char *name,
                                int flags, int track, int sample)
{
    int mode;
    int done = 0;
    int sound = rwm_sb_init_ok;
    int cnt = 1;
    int sync;
    int h;
    int pos;
    Smack *smk;
    int i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 618);
    if (smack_disabled)
        return;
    if (mouse_on)
        set_bk_mouse();
    if (flags & 0x20) {
        mode = fg_getmode();
        disable_vb();
        if (check_mouse_installed())
            fg_mousefin();
        fg_setmode(0x13);
        enable_vb();
    }
    if (flags & 8)
        sound = 0;
    if (flags & 0x10)
        h = 190;
    else
        h = 200;
    sync = sound;
    smk = SMACKOPEN(name, 0, 0);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, left, top, pitch, height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                ;
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            if (i == 1)
                play_track(track, sample, 0x40);
            if (sync)
                pos = get_track_fx_progress(track, smk->Frames);
            else {
                if (sound && get_track_fx_progress(track, smk->Frames) - i < 0)
                    sync = 1;
                pos = i;
            }
            if (pos - i < cnt)
                fg_vbpaste(0, 319, 0, h - 1, 0, h - 1);
            else {
                cnt++;
                if (cnt > 5)
                    sync = 0;
            }
            do {
                if (KEYISPRESSED(0x1c)) {
                    while (KEYISPRESSED(0x1c))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(0x39)) {
                    while (KEYISPRESSED(0x39))
                        ;
                    goto stop;
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    goto stop;
                }
                if (sync) {
                    while (pos - i < 0) {
                        pos = get_track_fx_progress(track, smk->Frames);
                        if (pos < 0) {
                            sync = 0;
                            pos = i;
                        }
                        if (KEYISPRESSED(0x3c))
                            break;
                        if (KEYISPRESSED(0x3b))
                            rc_error("doei");
                    }
                    done = 1;
                } else if (!(flags & 1))
                    done = 0;
            } while (!done && SMACKWAIT(smk));
        }
    }
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
    if (flags & 0x20) {
        debugmsg("disable vb---\n");
        disable_vb();
        debugmsg("vb disabled--\n");
        fg_setmode(mode);
        debugmsg("mode set--\n");
        if (check_mouse_installed()) {
            debugmsg("init mouse\n");
            INIT_MOUSE_SYSTEM();
            debugmsg("exit mouse\n");
        }
        debugmsg("enable vb---\n");
        enable_vb();
        xvga_clear_screen(0);
        xvga_do_screen_update();
        debugmsg("vb enabled--\n");
    }
}

/* 0x228f4. get_buffer_play_smack_ with buffer_play_smack_xy_'s placement; returns 1 for Enter or
   space, -1 for Esc, else 0. Line 761 is the game's. */
int get_buffer_play_smack_xy(char *buf, u32 left, u32 top, u32 pitch, u32 height, char *name,
                             int flags)
{
    int ret = 0;
    Smack *smk;
    u32 i;

    if (!init_smacker_ok)
        rc_error(" %s(%d) : smacker not initialized", "smacker.c", 761);
    if (smack_disabled)
        return 0;
    if (mouse_on)
        set_bk_mouse();
    smk = SMACKOPEN(name, 0, 0);
    if (!(flags & 2))
        SMACKCOLORREMAP(smk, palette, 255, 0);
    if (smk) {
        SMACKTOBUFFER(smk, left, top, pitch, height, buf, 0);
        for (i = 1; i <= smk->Frames; i++) {
            if (smk->NewPalette) {
                if (!(flags & 2))
                    xvga_set_palette(palette, 256, 0);
                else
                    xvga_set_palette(smk->Palette, 256, 0);
            }
            SMACKDOFRAME(smk);
            while (SMACKTOBUFFERRECT(smk, 0))
                if (!(flags & 4))
                    fg_vbpaste(smk->LastRectx, smk->LastRectx + smk->LastRectw - 1, smk->LastRecty,
                               smk->LastRecty + smk->LastRecth - 1, smk->LastRectx,
                               smk->LastRecty + smk->LastRecth - 1);
            if (i != smk->Frames)
                SMACKNEXTFRAME(smk);
            do {
                if (KEYISPRESSED(0x1c)) {
                    while (KEYISPRESSED(0x1c))
                        ;
                    ret = 1;
                    goto stop;
                }
                if (KEYISPRESSED(0x39)) {
                    while (KEYISPRESSED(0x39))
                        ;
                    ret = 1;
                    goto stop;
                }
                if (KEYISPRESSED(1)) {
                    while (KEYISPRESSED(1))
                        ;
                    ret = -1;
                    goto stop;
                }
            } while (!(flags & 1) && SMACKWAIT(smk));
        }
    }
stop:
    SMACKCLOSE(smk);
    if (mouse_on)
        get_bk_mouse();
    return ret;
}
