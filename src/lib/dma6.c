/* src/lib/dma6.c - Davilex SOUNDLIB dma6.c (REKEN's debug info names it C:\PROTMOD\SOUNDLIB\wc32\
   mod\dma6.c): the Sound Blaster driver - DSP and mixer ports, the 8237 DMA set-up, the sound-effect
   tracks and the IRQ handlers that mix them into the DMA buffer.

   CONFIRMED: the whole module, 0x1c5af-0x1e3c5 (0x1e16 bytes), is REKEN's 0x1ae4b-0x1cc61 at a
   constant 0x1764 below, byte-identical apart from fixups; every function of REKEN's module 22 is
   there in the same order, including five rrr_libmap.tsv leaves `unknown` because they are under 16
   bytes: get_sb_init_status_ 0x1c5af, get_mixer_frequency_ 0x1d2a0 (src/lib/tracker.c's fn_1d2a0),
   set_mixer_frequency_ 0x1d2a6, irq7_set_chain_varp_ 0x1dae2, snd_irq_busyp_ 0x1dae8. Its CONST
   (0x51c28, 0x2d0 bytes) and _DATA (0x5fe10, 0xa8 bytes) are identical to REKEN's too, so this file
   defines them; _BSS is 0x7f16c-0x7f8b4 (REKEN 0x66454 + 0x18d18).

   The CONST strings name two included files by __FILE__: "fxs.c" (the effect tracks, INIT_FXS ..
   busy_fx) and "irq7.c" (the handlers, init_irq7 .. UNMASK_IRQ7). File-level `#line` directives give
   __FILE__ those names; the line numbers (fxs.c 196; irq7.c 240, 250, 259, 279) are written as
   literals, because WCC 10.5 does not apply a `#line` inside a function body reliably (one was
   ignored, one came out one lower).
   Error codes as the game returns them: 1000 file not found, 2000 no DMA buffer, 3000 general,
   3001 bad DMA channel, 3002 bad IRQ, 3010 bad track, 3011 track busy.

   47 of 58 MATCH (src/check.sh, 2026-12-04); the other eleven are in src/nearmiss.txt (2 to 16
   instruction rows each). Five of the game's functions end in another's code - dsp_set_rate in
   dsp_set_time_const's last write, register_mod in add_fx2's returns, check_stereo_file in
   get_frequency_file's epilogue, init_snd in init_irq7's, newirq7_stereo_rm in newirq7_mono_rm's
   tail - and WCC reproduces each of those jumps once the two functions sit in one object. */

#include <stdio.h>
#include <stdlib.h>
#include <conio.h>
#include <dos.h>

typedef struct {                /* 0x12 bytes */
    unsigned char free;         /* +0x00: 1 = track idle */
    unsigned char *data;        /* +0x01 */
    int pos;                    /* +0x05 */
    int len;                    /* +0x09 */
    unsigned char mode;         /* +0x0d: 0 effect, 1 stereo/track effect, 2 the module player */
    unsigned char vol;          /* +0x0e */
    unsigned char stereo;       /* +0x0f */
    unsigned char left;         /* +0x10 */
    unsigned char right;        /* +0x11 */
} snd_track;

typedef struct {                /* 0x1a bytes */
    unsigned char *buf;         /* +0x00 */
    unsigned short size;        /* +0x04 */
    unsigned short page;        /* +0x06 */
    unsigned short offset;      /* +0x08 */
    char pad[12];
    int ok;                     /* +0x16 */
} dma_rec;

typedef struct {                /* a RIFF WAVE header, 0x2c bytes */
    char riff[4];
    int riff_len;
    char wave[8];
    int fmt_len;
    short format;
    short channels;             /* +0x16 */
    int rate;                   /* +0x18 */
    int byte_rate;              /* +0x1c */
    short align;
    short bits;
    char data[4];
    int data_len;               /* +0x28 */
} wave_info;

extern int  debugmsg(char *fmt, ...);                 /* 0x1f063, WINLIB rctools.c */
extern void rc_error(char *fmt, ...);                 /* 0x1be78 */
extern void *realalloc(int size);                     /* 0x2a78b */
extern void realfree(void *p);                        /* 0x2a833 */
typedef union {
    unsigned long l;
    struct {
        unsigned short off;
        unsigned short seg;
    } w;
} realptr;

extern unsigned long __cdecl RealPtr(void *p);        /* 0x2a8f9 */
extern FILE *snd_src_fopen(char *name);               /* 0x23031 */
extern int  snd_src_filelength(FILE *f);              /* 0x22fea */
extern void snd_src_fclose(FILE *f);                  /* 0x231bf */
extern void mod_poll_song(int n);                     /* 0x2b6b8, player.c */
extern short mod_stereo;                              /* 0x60442 */

int dma_buffer_size = 0x4000;                                     /* 0x5fe10 */
unsigned char irq_masks[8] = { 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80 };
unsigned char irq_unmasks[8] = { 0xff, 0xfd, 0xfb, 0xf7, 0xef, 0xdf, 0xbf, 0x7f };
int sb_addresses[8] = { 0x210, 0x220, 0x230, 0x240, 0x250, 0x260, 0x270, 0x280 }; /* 0x5fe24 */
int std_add = 1;                                                  /* 0x5fe44 */
unsigned irq_nr = 5;                                              /* 0x5fe48 */
int dma_channel_8 = 1;                                            /* 0x5fe4c */
int dma_channel_16 = 5;                                           /* 0x5fe50 */
unsigned char dma_masks[3] = { 6, 5, 3 };                         /* 0x5fe54 */
int sb_init_ok = 0;                                               /* 0x5fe57 */
int dma_buffer_toggle = 0;                                        /* 0x5fe5b */
int special_teller = 0;                                           /* 0x5fe5f */
int dma_page_flip = 0;                                            /* 0x5fe63 */
int max_tracks = 4;                                               /* 0x5fe67 */
unsigned volumes[10] = { 1, 256, 128, 85, 64, 1, 1, 1, 1, 0 };    /* 0x5fe6b */
unsigned short dma_mode = 1;                                      /* 0x5fe93 */
int dma_busy = 0;                                                 /* 0x5fe95 */
int mixer_frequency = -1;                                         /* 0x5fe99 */
int chain_yes = 0;                                                /* 0x5fe9d */
int rm_teller = 0;                                                /* 0x5fea1 */
int pm_teller = 0;                                                /* 0x5fea5 */
int rwm_irq_busyp = 0;                                            /* 0x5fea9 */
int irq7_set = 0;                                                 /* 0x5fead */
char irq_status_byte_ok = 0;                                      /* 0x5feb1 */
int sb_interval = 10;                                             /* 0x5feb2 */

realptr dma_buff_ptr;                                             /* 0x7f878 */
unsigned dsp_h;                                                   /* 0x7f87c */
unsigned dsp_l;                                                   /* 0x7f880 */
unsigned dsp_ver;                                                 /* 0x7f884 */
dma_rec dma;                                                      /* 0x7f894 */
unsigned short spec_seg;                                          /* 0x7f8ae */
unsigned short spec_off;                                          /* 0x7f8b0 */

#define SB          sb_addresses[std_add]
#define DSP_WAIT()  while (inp(SB + 0xc) & 0x80)
#define DSP_WRITE(v) { DSP_WAIT(); outp(SB + 0xc, v); }
#define IRQ_VECT    (irq_nr >= 10 ? irq_nr + 0x68 : irq_nr + 8)

/* 0x1c5af */
int get_sb_init_status(void)
{
    return sb_init_ok;
}

/* 0x1c5b5 */
void DSPOut(int v)
{
    DSP_WAIT();
    outp(SB + 0xc, v);
}

/* 0x1c5e4 */
int set_dsp_vars(short port, short irq, short dma)
{
    int i;

    for (i = 0; i < 8; i++)
        if (port == sb_addresses[i]) {
            std_add = i;
            break;
        }
    if (i == 8)
        return 3000;
    if ((unsigned short)dma > 1 && dma != 3) {
        dma_channel_8 = 1;
        return 3001;
    }
    dma_channel_8 = dma;
    switch (irq) {
    case 2:
    case 3:
    case 5:
    case 7:
    case 10:
        irq_nr = irq;
        break;
    default:
        return 3002;
    }
    return 0;
}

/* 0x1c67f */
short dsp_version(void)
{
    int i = 1000;
    unsigned char h, l;

    DSP_WRITE(0xe1);
    while (i-- && !(inp(SB + 0xe) & 0x80))
        ;
    h = inp(SB + 0xa);
    i = 1000;
    while (i-- && !(inp(SB + 0xe) & 0x80))
        ;
    l = inp(SB + 0xa);
    dsp_h = h;
    dsp_l = l;
    return (h << 8) + l;
}

/* 0x1c735 */
short dsp_stereop(void)
{
    int i = 1000;
    unsigned char h, l;

    DSP_WRITE(0xe1);
    while (i-- && !(inp(SB + 0xe) & 0x80))
        ;
    h = inp(SB + 0xa);
    i = 1000;
    while (i-- && !(inp(SB + 0xe) & 0x80))
        ;
    l = inp(SB + 0xa);
    dsp_h = h;
    dsp_l = l;
    return h >= 4;
}

/* 0x1c7e8 */
int disp_dsp_info(void)
{
    unsigned hi = dsp_ver >> 8;
    unsigned lo = dsp_ver & 0xff;

    printf("DSP VERSION:%d.%d\nDMA CHANNEL (8bit):%d\nDMA CHANNEL (16bit):%d\nINTERRUPT:%d\n"
           "PORT:%x\nDMA BUFFER:%d\nDMA PAGE FLIP:%s\n", hi, lo, dma_channel_8, dma_channel_16,
           irq_nr, SB, dma.size, dma_page_flip ? "YES" : "NO");
    return 0;
}

/* 0x1c85b */
void set_play_mode(unsigned mode)
{
    switch (mode) {
    case 0:
        mod_stereo = 0;
    case 1:
        dma_mode = mode;
        break;
    default:
        printf("unknown mode selected..\n");
    }
}

/* 0x1c884 */
void dsp_start(void)
{
    int len = dma_buffer_size / 2 - 1;
    short lo = len & 0xff;
    short hi = len >> 8;

    switch (dma_mode) {
    case 0:
        DSPOut(0x48);
        DSPOut(lo);
        DSPOut(hi);
        DSPOut(0x1c);
        break;
    case 1:
        DSP_WRITE(0xc6);
        DSP_WRITE(0x20);
        DSP_WRITE(lo);
        DSP_WRITE(hi);
        break;
    }
}

/* 0x1c980 */
int dsp_sneak(void)
{
    sb_init_ok = 1;
    return 0;
}

/* 0x1c98d */
int dsp_set_time_const(int rate)
{
    unsigned char tc = (65535 - 256000000 / rate) / 256;

    DSP_WRITE(0x40);
    DSP_WRITE(tc);
    return 0;
}

/* 0x1ca08. Its last write and return are dsp_set_time_const's (jmp 0x1c9f1). */
int dsp_set_rate(unsigned short rate)
{
    unsigned char lo = rate;
    unsigned char hi = rate >> 8;

    DSP_WRITE(0x41);
    DSP_WRITE(hi);
    DSP_WRITE(lo);
    return 0;
}

/* 0x1ca7f */
int dsp_set_data_length(unsigned char hi, unsigned char lo)
{
    DSP_WRITE(0x14);
    DSP_WRITE(hi);
    DSP_WRITE(lo);
    return 0;
}

#line 1 "fxs.c"

/* _BSS: Watcom does not lay these out in definition order but by where each is first declared
   (an earlier extern moves a symbol, so does defining it after functions). Defined here, at the
   start of the included fxs.c, and irq7.c's three at its start, the eleven fall in the game's order;
   defined with the others at the top, irq_status_word lands after dsp_l. */
snd_track snd_buffer[100];                                        /* 0x7f16c */

/* 0x1cb00 */
void __pascal INIT_FXS(void)
{
    int i;

    for (i = 0; i < max_tracks; i++) {
        snd_buffer[i].free = 1;
        snd_buffer[i].pos = 0;
        snd_buffer[i].len = 0;
        snd_buffer[i].stereo = 0;
        snd_buffer[i].mode = 0;
    }
}

/* 0x1cb3c */
int check_free_fx(void)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (snd_buffer[i].free)
            return 1;
    return 0;
}

/* 0x1cb63 */
int add_fx2(unsigned char *data, int len, unsigned char vol, unsigned char stereo)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (snd_buffer[i].free) {
            snd_buffer[i].pos = 0;
            snd_buffer[i].mode = 0;
            snd_buffer[i].left = 0xff;
            snd_buffer[i].right = 0xff;
            snd_buffer[i].stereo = stereo;
            snd_buffer[i].len = len;
            snd_buffer[i].data = data;
            if (vol < volumes[max_tracks])
                snd_buffer[i].vol = vol;
            else
                snd_buffer[i].vol = volumes[max_tracks];
            snd_buffer[i].free = 0;
            return 0;
        }
    return 1;
}

/* 0x1cc00. Its returns are add_fx2's (jmp 0x1cbfa, 0x1cbf5). */
int register_mod(unsigned char *data, int len, unsigned char vol, unsigned char stereo)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (snd_buffer[i].free) {
            snd_buffer[i].pos = 0;
            snd_buffer[i].mode = 2;
            snd_buffer[i].left = 0xff;
            snd_buffer[i].right = 0xff;
            snd_buffer[i].stereo = stereo;
            snd_buffer[i].len = len;
            snd_buffer[i].data = data;
            if (vol < volumes[max_tracks])
                snd_buffer[i].vol = vol;
            else
                snd_buffer[i].vol = volumes[max_tracks];
            snd_buffer[i].free = 0;
            return 0;
        }
    return 1;
}

/* 0x1cc9a */
int add_stereo_fx(unsigned char *data, int len, unsigned char vol, unsigned char stereo,
                  unsigned char left, unsigned char right)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (snd_buffer[i].free) {
            snd_buffer[i].pos = 0;
            snd_buffer[i].mode = 1;
            snd_buffer[i].stereo = stereo;
            snd_buffer[i].len = len;
            snd_buffer[i].left = left;
            snd_buffer[i].right = right;
            snd_buffer[i].data = data;
            if (vol < volumes[max_tracks])
                snd_buffer[i].vol = vol;
            else
                snd_buffer[i].vol = volumes[max_tracks];
            snd_buffer[i].free = 0;
            return 0;
        }
    return 1;
}

/* 0x1cd3f. 1 while the track plays (src/ calls it mix_track_free). */
int track_busyp(int track)
{
    if (track < 0 || track >= max_tracks)
        return 3010;
    return snd_buffer[track].free == 0;
}

/* 0x1cd62 */
int add_track_fx(int track, unsigned char *data, int len, unsigned char vol, unsigned char stereo,
                 unsigned char left, unsigned char right)
{
    if (track < 0 || track >= max_tracks)
        return 3010;
    if (snd_buffer[track].free) {
        snd_buffer[track].pos = 0;
        snd_buffer[track].mode = 1;
        snd_buffer[track].len = len;
        snd_buffer[track].data = data;
        snd_buffer[track].stereo = stereo;
        snd_buffer[track].left = left;
        snd_buffer[track].right = right;
        if (vol < volumes[max_tracks])
            snd_buffer[track].vol = vol;
        else
            snd_buffer[track].vol = volumes[max_tracks];
        snd_buffer[track].free = 0;
        return 0;
    }
    return 3011;
}

/* 0x1ce02 */
int stop_track_fx(int track)
{
    if (track < 0 || track >= max_tracks)
        return 3010;
    snd_buffer[track].free = 1;
    snd_buffer[track].pos = 0;
    return 0;
}

/* 0x1ce2b. The illegal-track message does not stop it: rc_error returns here. */
int get_track_fx_progress(int track, int scale)
{
    double d = (double)snd_buffer[track].pos * scale;
    int r;

    if (track < 0 || track >= max_tracks)
        rc_error(" %s(%d) : reference to illegal track # %d (0..%d)\n", __FILE__, 196, track,
                 max_tracks);
    if (snd_buffer[track].len <= 0)
        return -1;
    if (snd_buffer[track].free)
        return -1;
    r = d / snd_buffer[track].len;
    return r;
}

/* 0x1ceab */
int set_vol_fx2(unsigned char *data, unsigned char vol)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (!snd_buffer[i].free && data == snd_buffer[i].data) {
            snd_buffer[i].vol = vol;
            return 1;
        }
    return 0;
}

/* 0x1cee7 */
short get_vol_fx2(unsigned char *data)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (!snd_buffer[i].free && data == snd_buffer[i].data)
            return snd_buffer[i].vol;
    return -1;
}

/* 0x1cf21. The second argument is not used (EDX is clobbered unsaved, src/lib/sndbuf.c passes
   the sample's end). */
short busy_fx(unsigned char *data, unsigned char *end)
{
    int i;

    for (i = 0; i < max_tracks; i++)
        if (!snd_buffer[i].free && data == snd_buffer[i].data)
            return 1;
    return 0;
}

#line 400 "dma6.c"

/* 0x1cf52. The 8237's address, count and page ports of the 8-bit channel. NEAR MISS (13 rows,
   src/nearmiss.txt): the game keeps page, offset and the 0xff mask in stack slots; `volatile` on the
   mask is a stand-in that gets closest (22 rows without it), not a claim about the source. */
unsigned char InitDMADSP(dma_rec *d, int rate)
{
    unsigned short addr, count, page_port;
    volatile int mask = 0xff;
    unsigned short off;
    unsigned short page;

    switch (dma_channel_8) {
    case 0:
        addr = 0;
        count = 1;
        page_port = 0x87;
        break;
    case 1:
        addr = 2;
        count = 3;
        page_port = 0x83;
        break;
    case 3:
        addr = 6;
        count = 7;
        page_port = 0x82;
        break;
    default:
        return 0;
    }
    page = d->page;
    off = d->offset;
    outp(0xa, (short)dma_channel_8 | 4);
    outp(0xc, 0);
    outp(0xb, (short)dma_channel_8 | 0x58);
    outp(count, ((short)dma_buffer_size - 1) & mask);
    outp(count, (dma_buffer_size - 1) >> 8);
    outp(page_port, page);
    outp(addr, off & mask);
    outp(addr, off >> 8);
    outp(0xa, dma_channel_8);
    switch (dma_mode) {
    case 0:
        dsp_set_time_const(rate);
        break;
    case 1:
        dsp_set_rate(rate);
        break;
    }
    DSPOut(0xd1);
    return 1;
}

/* 0x1d060. Non-zero (the linear address) if the buffer at seg:off does not cross a 64K page.
   `end` is written through a pointer: with its address taken WCC spills the end address to [esp]
   as the game does (0x1d078). `-oxa` gives the same bytes from the plain spelling, but the module
   is not -oa (11 dma6.c MATCHes break under it), so the address-taken local stands in for whatever
   the original did to `end`. */
unsigned long same_pagep(unsigned short seg, unsigned short off)
{
    unsigned long end;
    unsigned long start = ((unsigned long)seg << 4) + off;
    unsigned long *p = &end;

    *p = dma_buffer_size + start - 1;

    if ((start >> 16) != (end >> 16))
        start = 0;
    return start;
}

/* 0x1d091. Allocates real-mode blocks until one lies within a 64K page, then frees the others. */
int AllocateDMABuffer(dma_rec *d)
{
    void *bad[100];
    realptr rp;
    char failed = 1;
    char done = 0;
    int n = 0;
    int i;
    int ok;

    do {
        d->buf = realalloc(dma_buffer_size);
        rp.l = RealPtr(d->buf);
        if (d->buf != 0) {
            if ((ok = same_pagep(rp.w.seg, rp.w.off)) != 0) {
                spec_seg = rp.w.seg;
                failed = 0;
                done = 1;
                dma_buff_ptr = rp;
                spec_off = rp.w.off;
            } else
                bad[n++] = d->buf;
        } else
            done = 1;
    } while (!done);
    if (failed) {
        n++;
        ok = 0;
    }
    for (i = 0; i < n - 1; i++)
        realfree(bad[i]);
    return ok;
}

/* 0x1d17a */
int alloc_dma_buffer(dma_rec *d)
{
    unsigned lin;
    int page;
    unsigned i;

    if ((d->ok = AllocateDMABuffer(d)) == 0)
        return 2000;
    page = dma_buff_ptr.w.seg >> 12;
    lin = ((dma_buff_ptr.w.seg & 0xfff) << 4) + dma_buff_ptr.w.off;
    if (lin >= 0x10000) {
        page++;
        lin -= 0x10000;
    }
    d->page = page;
    d->offset = lin;
    d->size = dma_buffer_size;
    for (i = 0; i < dma_buffer_size; i++)
        d->buf[i] = 0;
    return 0;
}

/* 0x1d1ee */
void __pascal SB_RESET_CARD(void)
{
    int i;

    outp(SB + 6, 1);
    for (i = 0; i < 6; i++)
        inp(0x61);
    outp(SB + 6, 0);
}

/* 0x1d225 */
int sb_init_card(void)
{
    int i;

    for (i = 0; i < 400; i++)
        if ((inp(SB + 0xe) & 0x80) && inp(SB + 0xa) == 0xaa) {
            sb_init_ok = 1;
            return 1;
        }
    sb_init_ok = 0;
    return 0;
}

/* 0x1d282 */
int init_dma(dma_rec *d, int rate)
{
    if (alloc_dma_buffer(d))
        return 3000;
    InitDMADSP(d, rate);
    return 0;
}

/* 0x1d2a0 */
int get_mixer_frequency(void)
{
    return mixer_frequency;
}

/* 0x1d2a6 */
void set_mixer_frequency(int f)
{
    mixer_frequency = f;
}

/* The SB Pro mixer volume registers; on an SB16 (DSP 4+) the value goes in as given. */

/* 0x1d2ac */
int mixer_voice_volume(unsigned char vol)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    if (dsp_h < 4) {
        outp(SB + 4, 4);
        v = inp(SB + 5);
        vol &= 0xee;
        v &= 0x11;
        v |= vol;
    } else
        v = vol;
    outp(SB + 4, 4);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d329 */
int mixer_master_volume(unsigned char vol)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    if (dsp_h < 4) {
        outp(SB + 4, 0x22);
        v = inp(SB + 5);
        vol &= 0xee;
        v &= 0x11;
        v |= vol;
    } else
        v = vol;
    outp(SB + 4, 0x22);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d3a6 */
int mixer_midi_volume(unsigned char vol)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    if (dsp_h < 4) {
        outp(SB + 4, 0x26);
        v = inp(SB + 5);
        vol &= 0xee;
        v &= 0x11;
        v |= vol;
    } else
        v = vol;
    outp(SB + 4, 0x26);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d423 */
int mixer_line_volume(unsigned char vol)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    if (dsp_h < 4) {
        outp(SB + 4, 0x2e);
        v = inp(SB + 5);
        vol &= 0xee;
        v &= 0x11;
        v |= vol;
    } else
        v = vol;
    outp(SB + 4, 0x2e);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d4a0 */
int mixer_cd_volume(unsigned char vol)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    if (dsp_h < 4) {
        outp(SB + 4, 0x28);
        v = inp(SB + 5);
        vol &= 0xee;
        v &= 0x11;
        v |= vol;
    } else
        v = vol;
    outp(SB + 4, 0x28);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d51d */
int mixer_set_stereo(unsigned char on)
{
    unsigned char v;

    if (!sb_init_ok)
        return 3000;
    outp(SB + 4, 0xe);
    v = inp(SB + 5);
    on &= 1;
    v &= 0xfe;
    v |= on;
    outp(SB + 4, 0xe);
    outp(SB + 5, v);
    return 0;
}

/* The SB16 mixer's left/right register pairs: gains keep the top two bits, tone the top four. */

/* 0x1d58b */
int mixer_set_output_gain(unsigned char l, unsigned char r)
{
    unsigned char v;

    if (!sb_init_ok && dsp_h < 4)
        return 3000;
    outp(SB + 4, 0x41);
    v = inp(SB + 5);
    l &= 0xc0;
    v &= 0x3f;
    v |= l;
    outp(SB + 4, 0x41);
    outp(SB + 5, v);
    outp(SB + 4, 0x42);
    v = inp(SB + 5);
    r &= 0xc0;
    v &= 0x3f;
    v |= r;
    outp(SB + 4, 0x42);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d655: register 0x40 first, then 0x3f */
int mixer_set_input_gain(unsigned char l, unsigned char r)
{
    unsigned char v;

    if (!sb_init_ok && dsp_h < 4)
        return 3000;
    outp(SB + 4, 0x40);
    v = inp(SB + 5);
    l &= 0xc0;
    v &= 0x3f;
    v |= l;
    outp(SB + 4, 0x40);
    outp(SB + 5, v);
    outp(SB + 4, 0x3f);
    v = inp(SB + 5);
    r &= 0xc0;
    v &= 0x3f;
    v |= r;
    outp(SB + 4, 0x3f);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d71f */
int mixer_set_treble(unsigned char l, unsigned char r)
{
    unsigned char v;

    if (!sb_init_ok && dsp_h < 4)
        return 3000;
    outp(SB + 4, 0x44);
    v = inp(SB + 5);
    l &= 0xf0;
    v &= 0xf;
    v |= l;
    outp(SB + 4, 0x44);
    outp(SB + 5, v);
    outp(SB + 4, 0x45);
    v = inp(SB + 5);
    r &= 0xf0;
    v &= 0xf;
    v |= r;
    outp(SB + 4, 0x45);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d7e9 */
int mixer_set_bass(unsigned char l, unsigned char r)
{
    unsigned char v;

    if (!sb_init_ok && dsp_h < 4)
        return 3000;
    outp(SB + 4, 0x46);
    v = inp(SB + 5);
    l &= 0xf0;
    v &= 0xf;
    v |= l;
    outp(SB + 4, 0x46);
    outp(SB + 5, v);
    outp(SB + 4, 0x47);
    v = inp(SB + 5);
    r &= 0xf0;
    v &= 0xf;
    v |= r;
    outp(SB + 4, 0x47);
    outp(SB + 5, v);
    return 0;
}

/* 0x1d8b3. Reads a .WAV header into *wi and its samples into a new buffer, *len their count. */
unsigned char *load_wave_file(char *name, wave_info *wi, int *len)
{
    int n;
    char tag[4];
    int size;
    unsigned char *buf;
    FILE *f;

    debugmsg("opening %s\n", name);
    f = snd_src_fopen(name);
    if (f == NULL)
        return NULL;
    debugmsg("succeeded\n");
    size = snd_src_filelength(f);
    debugmsg("filelength %d\n", size);
    fread(wi, 0x2c, 1, f);
    if (wi->data_len <= 0) {
        snd_src_fclose(f);
        debugmsg("data size %d < 0 -> so quit\n", wi->data_len);
        return NULL;
    }
    buf = malloc(size + 410);
    if (buf == NULL)
        return NULL;
    debugmsg("<%s> malloc size %d\n", name, size + 410);
    fread(buf, wi->data_len, 1, f);
    *len = wi->data_len;
    debugmsg("<%s> data size %d\n", name, wi->data_len);
    fread(tag, 4, 1, f);
    fread(&n, 1, 4, f);
    debugmsg("<%4.4s> %d\n", tag, n);
    debugmsg("data size read\n");
    snd_src_fclose(f);
    debugmsg("wave doei\n");
    return buf;
}

/* 0x1da00 */
int get_wave_info_file(char *name, wave_info *wi)
{
    FILE *f;

    debugmsg("getting wave info <%s>\n", name);
    f = snd_src_fopen(name);
    if (f == NULL)
        return 1000;
    fread(wi, 0x2c, 1, f);
    debugmsg("done %d,%d\n", wi->byte_rate, wi->rate);
    snd_src_fclose(f);
    return 0;
}

/* 0x1da61 */
int get_frequency_file(char *name)
{
    wave_info wi;
    FILE *f;

    f = snd_src_fopen(name);
    if (f == NULL)
        return 1000;
    fread(&wi, 0x2c, 1, f);
    snd_src_fclose(f);
    return wi.byte_rate;
}

/* 0x1daa0. Its returns are get_frequency_file's epilogue (jmp 0x1da98). */
short check_stereo_file(char *name)
{
    wave_info wi;
    FILE *f;

    f = snd_src_fopen(name);
    if (f == NULL)
        return 1000;
    fread(&wi, 0x2c, 1, f);
    snd_src_fclose(f);
    return wi.channels >= 2;
}

#line 200 "irq7.c"

int irq_status_word;                                              /* 0x7f874 */
void (__interrupt __far *oldirq7)();                              /* 0x7f888 */
void (__interrupt __far *checkirq7)();                            /* 0x7f88e */

/* 0x1dae2 */
void irq7_set_chain_varp(int v)
{
    chain_yes = v;
}

/* 0x1dae8 */
int snd_irq_busyp(void)
{
    return rwm_irq_busyp;
}

/* 0x1daee. Mixes the next half of the DMA buffer: each byte the sum of the tracks (0x80 for an
   idle one) divided by max_tracks. A stereo sample is the mean of its two bytes. */
void __interrupt __far newirq7_mono_rm(void)
{
    unsigned i, t, sum, v, w;
    int poll, mod_track;
    int st;
    unsigned w2;

    rwm_irq_busyp = 1;
    rm_teller++;
    if (dsp_h < 4)
        inp(SB + 0xe);
    else {
        outp(SB + 4, 0x82);
        st = inp(SB + 5) & 1;
        if (!st && chain_yes)
            _chain_intr(oldirq7);
    }
    dma_busy = 1;
    for (i = dma_buffer_size / 2 * dma_buffer_toggle;
         i < dma_buffer_size / 2 * (dma_buffer_toggle + 1); i++) {
        poll = 0;
        sum = 0;
        for (t = 0; t < max_tracks; t++) {
            if (snd_buffer[t].free) {
                sum += 0x80;
                continue;
            }
            if (snd_buffer[t].mode == 2) {
                if (snd_buffer[t].len - 1 <= snd_buffer[t].pos) {
                    poll = 1;
                    mod_track = t;
                }
            } else if (snd_buffer[t].pos >= snd_buffer[t].len) {
                snd_buffer[t].free = 1;
                sum += 0x80;
                snd_buffer[t].pos = 0;
                continue;
            }
            if (!snd_buffer[t].stereo) {
                if (snd_buffer[t].vol < volumes[max_tracks])
                    v = snd_buffer[t].data[snd_buffer[t].pos++];
                else
                    v = snd_buffer[t].data[snd_buffer[t].pos++];
            } else if (snd_buffer[t].vol < volumes[max_tracks]) {
                w = snd_buffer[t].data[snd_buffer[t].pos++];
                w += snd_buffer[t].data[snd_buffer[t].pos++];
                v = w >> 1;
            } else {
                w2 = snd_buffer[t].data[snd_buffer[t].pos++];
                w2 += snd_buffer[t].data[snd_buffer[t].pos++];
                v = w2 >> 1;
            }
            sum += v;
        }
        if (poll) {
            mod_poll_song(1);
            snd_buffer[mod_track].pos = 0;
        }
        if (sum)
            dma.buf[i] = sum / max_tracks;
    }
    dma_busy = 0;
    dma_buffer_toggle = !dma_buffer_toggle;
    if (dsp_h >= 4)
        inp(SB + 0xe);
    rwm_irq_busyp = 0;
    if (irq_nr > 8)
        outp(0xa0, 0x20);
    outp(0x20, 0x20);
}

/* 0x1dda9. The same for stereo output: a mono track's byte goes to both channels (pos moves on
   every second output byte). Its tail is newirq7_mono_rm's (jmp 0x1dd45). */
void __interrupt __far newirq7_stereo_rm(void)
{
    unsigned i, t, sum, end, c;
    int poll, mod_track;
    int st;

    rwm_irq_busyp = 1;
    rm_teller++;
    if (dsp_h < 4)
        inp(SB + 0xe);
    else {
        outp(SB + 4, 0x82);
        st = inp(SB + 5) & 1;
        if (!st && chain_yes)
            _chain_intr(oldirq7);
    }
    end = (dma_buffer_toggle + 1) * (dma_buffer_size / 2);
    i = dma_buffer_toggle * (dma_buffer_size / 2);
    dma_busy = 1;
    for (; i < end; i++) {
        poll = 0;
        sum = 0;
        for (t = 0; t < max_tracks; t++) {
            if (snd_buffer[t].free) {
                sum += 0x80;
                continue;
            }
            if (snd_buffer[t].mode == 2) {
                if (snd_buffer[t].len - 1 <= snd_buffer[t].pos) {
                    poll = 1;
                    mod_track = t;
                }
            } else if (snd_buffer[t].pos >= snd_buffer[t].len) {
                snd_buffer[t].free = 1;
                sum += 0x80;
                snd_buffer[t].pos = 0;
                continue;
            }
            if (!snd_buffer[t].stereo) {
                c = snd_buffer[t].data[snd_buffer[t].pos];
                if (c)
                    sum += c;
                if (i & 1)
                    snd_buffer[t].pos++;
            } else {
                c = snd_buffer[t].data[snd_buffer[t].pos];
                if (c)
                    sum += snd_buffer[t].data[snd_buffer[t].pos++];
                else
                    snd_buffer[t].pos++;
            }
        }
        if (!(i & 1) && poll) {
            mod_poll_song(1);
            snd_buffer[mod_track].pos = 0;
        }
        if (sum)
            dma.buf[i] = sum / max_tracks;
    }
    dma_busy = 0;
    dma_buffer_toggle = !dma_buffer_toggle;
    if (dsp_h >= 4)
        inp(SB + 0xe);
    rwm_irq_busyp = 0;
    if (irq_nr > 8)
        outp(0xa0, 0x20);
    outp(0x20, 0x20);
}

/* 0x1df82 */
int init_irq7(void)
{
    if (irq7_set) {
        debugmsg(" %s(%d) : error : irq int twice\n", __FILE__, 240);
        return 3000;
    }
    oldirq7 = _dos_getvect(IRQ_VECT);
    switch (dma_mode) {
    case 0:
        _dos_setvect(IRQ_VECT, newirq7_mono_rm);
        checkirq7 = _dos_getvect(IRQ_VECT);
        if (checkirq7 != newirq7_mono_rm) {
            debugmsg(" %s(%d) : error : irq set failed\n", __FILE__, 250);
            return 3000;
        }
        break;
    case 1:
        _dos_setvect(IRQ_VECT, newirq7_stereo_rm);
        checkirq7 = _dos_getvect(IRQ_VECT);
        if (checkirq7 != newirq7_stereo_rm) {
            debugmsg(" %s(%d) : error : irq set failed\n", __FILE__, 259);
            return 3000;
        }
        break;
    }
    irq7_set = 1;
    return 0;
}

/* 0x1e0ef. Waits (at most a million polls) for a running handler before restoring the vector. */
int exit_irq7(void)
{
    int i;

    if (irq7_set) {
        i = 0;
        while (rwm_irq_busyp && i++ < 1000000)
            ;
        _dos_setvect(IRQ_VECT, oldirq7);
        debugmsg("irq reset : %d\n", i);
        irq7_set = 0;
    } else {
        debugmsg(" %s(%d) : error : irq reset twice\n", __FILE__, 279);
        return 3000;
    }
    checkirq7 = _dos_getvect(IRQ_VECT);
    switch (dma_mode) {
    case 0:
        if (checkirq7 == newirq7_mono_rm) {
            debugmsg("exit irq mono failed");
            putch(7);
            return 3000;
        }
        break;
    case 1:
        if (checkirq7 == newirq7_stereo_rm) {
            debugmsg("exit irq stereo failed");
            putch(7);
            return 3000;
        }
        break;
    }
    return 0;
}

/* 0x1e200 */
void __pascal MASK_IRQ7(void)
{
    if (irq_nr < 8) {
        if (irq_status_byte_ok)
            irq_status_byte_ok = 0;
        outp(0x21, irq_status_word);
    } else {
        if (irq_status_byte_ok)
            irq_status_byte_ok = 0;
        outp(0xa1, irq_status_word);
    }
}

/* 0x1e23c */
void __pascal UNMASK_IRQ7(void)
{
    int mask;

    if (irq_nr < 8) {
        if (!irq_status_byte_ok) {
            irq_status_byte_ok = 1;
            irq_status_word = inp(0x21);
        }
        outp(0x21, irq_status_word & ~(1 << irq_nr));
    } else {
        if (!irq_status_byte_ok)
            irq_status_byte_ok = 1;
        mask = ~(1 << (irq_nr - 8));
        irq_status_word = inp(0xa1);
        outp(0xa1, irq_status_word & mask);
    }
}

#line 500 "dma6.c"

/* 0x1e2b3 */
void set_snd_interval(int n)
{
    if (n > 0 && n <= 20)
        sb_interval = n;
}

/* 0x1e2c2. Its return is init_irq7's (jmp 0x1e0e8). */
int init_snd(wave_info *wi)
{
    SB_RESET_CARD();
    sb_init_card();
    debugmsg("init fxs\n");
    INIT_FXS();
    debugmsg("get dsp version\n");
    dsp_ver = dsp_version();
    debugmsg("get dsp version = %d\n", dsp_ver);
    debugmsg("init irq\n");
    init_irq7();
    debugmsg("exit irq\n");
    UNMASK_IRQ7();
    dma_buffer_size = wi->byte_rate / sb_interval;
    debugmsg("buffer size = %d, %d\n", dma_buffer_size, wi->byte_rate);
    set_mixer_frequency(wi->byte_rate);
    if (dma_buffer_size & 1)
        dma_buffer_size++;
    debugmsg("init dma %d\n", wi->rate);
    init_dma(&dma, wi->rate);
    debugmsg("dsp go\n");
    dsp_start();
    debugmsg("exit function\n");
    return 0;
}

/* 0x1e3aa */
void exit_snd(void)
{
    DSPOut(0xd0);
    MASK_IRQ7();
    exit_irq7();
}
