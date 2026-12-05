/* rcpcx.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\rcpcx.c): PCX/PCC loading, saving and the
   palette fades. All of RRR.EXE's 0x23290-0x23efe, 24 functions in RKLEUR's and topo's order
   (rrr_names.txt). Names: REKEN's debug info for the nine functions whose bytes equal its copy,
   RKLEUR's and topo's for the rest. A lower-case `name_` is a register call written without the `_`,
   an upper-case name is __pascal (FADE_AWAY's `ret 0xc` at 0x23337, SET_PCX_PALETTE's `ret 4`).
   Status 2026-12-05: 22 of 24 MATCH; read_pcx_line and read_pcx_line2 are near misses (a byte
   register choice, src/nearmiss.txt). The module's globals (header, the palette, depth, width,
   image_bytes) are BSS and stay extern. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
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
extern void __cdecl fg_makepcx(int x0, int x1, int y0, int y1, char *name);  /* 0x20d1f, MAKEPCX.ASM */
extern void __cdecl fg_makegif(int x0, int x1, int y0, int y1, char *name);  /* 0x322bb, MAKEGIF.ASM */

/* The game's own screen geometry (src/rrr.h 199-248): the buffer plus its two shorts. Declared
   byte-pointed here because rcpcx.c does arithmetic on it and Watcom rejects `void *` arithmetic. */
extern short screen_w, screen_h;                        /* 0x7f95e, 0x7f962 */
extern unsigned char *screen_buf;                       /* 0x7f954 */

/* src/rrr.h's `palette[256][3]`, the game's own DAC mirror. */
extern unsigned char palette[768];                      /* 0x7fd38 */

/* pal.c (the previous WINLIB module): installed by SET_PCX_PALETTE's second arm. */
void __pascal SET_VGA_PALETTE(unsigned char *rgb, int n);   /* 0x23293 */
void __pascal GET_VGA_PALETTE(unsigned char *rgb, int n);   /* 0x3227c */

/* The 128-byte PCX header rcpcx.c reads every file's start into (RKLEUR/topo rcpcx.c `_header`). */
typedef struct {
    char  manufacturer;     /* +0x00, 10 */
    char  version;          /* +0x01, 5 */
    char  encoding;
    char  bits_per_pixel;
    short xmin, ymin;       /* +0x04, +0x06 */
    short xmax, ymax;       /* +0x08, +0x0a */
    short hdpi, vdpi;
    char  colormap[48];     /* +0x10 */
    char  reserved;
    char  nplanes;
    short bytes_per_line;   /* +0x42 */
    char  filler[60];
} pcx_header;

extern pcx_header header;                                     /* 0x7fcb8 */
extern int depth;                                             /* 0x80038 */
extern int width;                                             /* 0x8003c */
extern int image_bytes;                                       /* 0x80040 */
extern int mouse_on;                                          /* 0x80cf8, REKEN mouse.c `_mouse_on` */
extern void set_bk_mouse(void);                               /* 0x29790 */
extern void get_bk_mouse(void);                               /* 0x297c1 */
extern void rc_error(char *fmt, ...);                         /* 0x1be78 */
extern void debugmsg(char *fmt, ...);                         /* 0x1f063 */
extern void xvga_do_screen_update(void);                      /* 0x1f604, rctools.c */
extern FILE *xvga_src_fopen(char *name);                      /* 0x22c71, fileio.c */
extern short xvga_src_fseek(FILE *fp, long offset, short whence);  /* 0x22b58 (`test ax,ax` at 0x235bf) */
extern long xvga_src_filelength(FILE *fp);                    /* 0x22c2a */
extern void xvga_src_fclose(FILE *fp);                        /* 0x22e32 */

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

/* 0x233f3. One RLE-packed PCX line into dst, image_bytes long; returns the bytes written. Its
   epilogue (0x2343f) is shared by read_pcx_line2, load_pcx_file and write_pcx_line. */
int read_pcx_line(unsigned char *dst, FILE *f)
{
    int n = 0;
    unsigned char c;
    int cnt;

    do {
        c = fgetc(f);
        if ((c & 0xc0) == 0xc0) {
            cnt = c & 0x3f;
            memset(dst + n, (unsigned char)fgetc(f), cnt);
            n += cnt;
        } else {
            dst[n] = c;
            n++;
        }
    } while (n < image_bytes);
    return n;
}

/* 0x23445. The same with colour 255 transparent (left as it is); line 155 is the game's. */
int read_pcx_line2(unsigned char *dst, FILE *f)
{
    int n = 0;
    unsigned char c;
    int cnt;

    if (screen_w * 2 < image_bytes)
        rc_error("%s(%d) : read_pcx_line out of bounds", "rcpcx.c", 155);
    do {
        c = fgetc(f);
        if ((c & 0xc0) == 0xc0) {
            cnt = c & 0x3f;
            c = fgetc(f);
            if (c < 255)
                memset(dst + n, c, cnt);
            n += cnt;
        } else if (c < 255)
            dst[n++] = c;
        else
            n++;
    } while (n < image_bytes);
    return n;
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

/* 0x23502. depth PCX lines into the screen buffer. */
void __pascal UNPACK_PCX_FILE_SCREEN(FILE *f)
{
    int i;
    unsigned char *p = screen_buf;

    if (screen_h <= depth)
        depth = screen_h;
    for (i = 0; i < depth; i++) {
        read_pcx_line(p, f);
        p += screen_w;
    }
}

/* ---- 0x23544 -------------------------------------------------------------------------------- */

/* The unpack helper this and the two functions below call: destination in EAX, source in EDX, so a
   register call (0x23583/0x23529). RRR's copy of it is the `unknown` row 0x233f3-0x23445, so it has
   no REKEN name to borrow and keeps its placeholder. */

/* The image size rcpcx.c unpacks into: three adjacent dwords at 0x80038/0x8003c/0x80040, here the
   row count, clamped to the screen height at 0x23555-0x2355e (`if (screen_h <= depth)` - the load
   comes before the `dec`, so the test is on screen_h itself). REKEN's debug info names exactly three
   data globals for rcpcx.c after its palette - `_depth`, `_width`, `_image_bytes` - adjacent at
   2:0x27028/0x2702c/0x27030 (wdbg.py globals), and the rcpcx.c block here uses three adjacent dwords
   with the second one clamped against screen_w (0x237a3-0x237ab, in the davilex-diff variant) and the
   third loaded from the word at 0x7fcfa (0x237b0). STRONGLY SUPPORTED mapping, same order. */
/* __pascal (src, x, row): unpack PCC rows into the screen buffer at column x, starting at row.
   The row index in the address is `row + i`: WCC strength-reduces that sum into a second counter,
   which is why the bytes have two counters - EBX holds row+i (the param loaded at 0x23563, `inc ebx`
   per round, 0x23572 `imul eax,ebx`) and ECX counts the rounds against the global, re-read at
   0x23588 every round. `screen_buf + (screen_w * (row + i) + x)` with the inner parentheses is what
   gives the game's `lea edx,[eax+edi]` + `add eax,edx` (0x23575/0x2357e); the same expression written
   `screen_buf + screen_w * row + x` with two explicit counters is 11 rows and parenthesising it alone
   9, `screen_buf + screen_w * (row + i) + x` 3, and no spelling of two explicit counters reaches 0
   (24 variants, .work/pi/UNPACK_PCC_FILE_SCREEN v.py/v2.py). Its one caller is 0x23c63, inside the
   davilex-diff row 0x2369f-0x23c7a (E8 scan of the code object). */
void __pascal UNPACK_PCC_FILE_SCREEN(FILE *src, int x, int row)
{
    int i;

    if (screen_h <= depth)
        depth = screen_h - 1;
    for (i = 0; i < depth; i++)
        read_pcx_line(screen_buf + (screen_w * (row + i) + x), src);
}

/* 0x23595. The 768-byte palette at the end of a PCX file into palette, as 6-bit DAC values. */
int load_pcc_palette(char *name)
{
    FILE *f;
    int i;

    if ((f = xvga_src_fopen(name)) == NULL)
        return 1000;
    if (xvga_src_fseek(f, -768, SEEK_END))
        if (fread(palette, 768, 1, f) == 768)
            for (i = 0; i < 768; i++)
                palette[i] = palette[i] >> 2;
    xvga_src_fclose(f);
    return 0;
}

/* 0x23607. n PCX lines into dst, stride bytes apart. */
void unpack_pcc_file_buffer(FILE *f, char *dst, int stride, int n)
{
    unsigned char buf[1024];
    int i;
    int len;

    for (i = 0; i < n; i++) {
        len = read_pcx_line(buf, f);
        memcpy(dst + stride * i, buf, len);
    }
}

/* ---- 0x2365e -------------------------------------------------------------------------------- */

/* __pascal (src, dst, stride, n): the same for a plain buffer. The destination address is the
   strength-reduced `dst + stride * i`: the game takes its start value as `imul ebx, edi, 0`
   (0x2366d, stride times the initial i) plus dst, and adds stride every round (0x23682). The two
   middle parameters are (dst, stride) in that order: 0x23669 reads the stride at [esp+0x14] = the
   third parameter pushed and 0x23672 the base at [esp+0x18] = the second (the reverse order is 2 rows). */
void __pascal UNPACK_PCC_FILE_BUFFER2(FILE *src, char *dst, int stride, int n)
{
    int i;

    for (i = 0; i < n; i++)
        read_pcx_line2(dst + stride * i, src);
}

/* ---- 0x2368e -------------------------------------------------------------------------------- */

/* __pascal, four params, only the last one ([esp+4], `ret 0x10`) read: an empty counting loop over
   n - 1, with the counter left in EAX. A stub - no E8 call to it anywhere in the code object. */
void __pascal UNPACK_PCC_BUFFER_BUFFER(void *a, void *b, void *c, int n)
{
    int i;

    for (i = 0; i < n - 1; i++)
        ;
}

/* 0x2369f. A PCX file: flags 1 unpacks the image to the screen buffer, 2 reads the palette, 2|4 sets
   it, 8 updates the display. Lines 294-332 are the game's. */
int load_pcx_file(char *name, int flags)
{
    int i;
    FILE *f;
    unsigned char pal[768];

    if ((f = xvga_src_fopen(name)) == NULL) {
        rc_error("%s(%d) : file <%s> could not open", "rcpcx.c", 294, name);
        return 1000;
    }
    fread(&header, 128, 1, f);
    if (ferror(f)) {
        rc_error("%s(%d) : file <%s> read/write error <%s>\n", "rcpcx.c", 303, name, sys_errlist[errno]);
        xvga_src_fclose(f);
        return 1001;
    }
    if ((flags & 1) && header.manufacturer == 10 && header.version == 5) {
        width = header.xmax - header.xmin;
        depth = header.ymax - header.ymin + 1;
        if (screen_h < depth)
            depth = screen_h;
        if (screen_w < width)
            width = screen_w;
        image_bytes = header.bytes_per_line;
        if (mouse_on)
            set_bk_mouse();
        UNPACK_PCX_FILE_SCREEN(f);
        if (mouse_on)
            get_bk_mouse();
    }
    if (flags & 2) {
        xvga_src_fseek(f, -768, SEEK_END);
        fread(pal, 768, 1, f);
        if (ferror(f))
            rc_error(" %s(%d) : error reading\n", "rcpcx.c", 332);
        for (i = 0; i < 768; i++)
            palette[i] = pal[i] >> 2;
    }
    if ((flags & 6) == 6)
        xvga_set_palette(palette, 256, 0);
    if (flags & 8)
        xvga_do_screen_update();
    xvga_src_fclose(f);
    return 0;
}

/* 0x23883. A PCC (PCX) file into a new buffer of (w + 10) x (h + 2) bytes; *w and *h get its size.
   Lines 361-389 are the game's. The buffer is not initialised: a file that is not PCX 5 returns
   whatever the slot holds. */
char *load_pcc_file_buffer(char *name, int *w, int *h)
{
    char *buf;
    FILE *f;

    if ((f = xvga_src_fopen(name)) == NULL) {
        rc_error("%s(%d) : file <%s> could not open", "rcpcx.c", 361, name);
        return NULL;
    }
    fread(&header, 128, 1, f);
    debugmsg(" %s(%d)  : header read]\n", "rcpcx.c", 367);
    if (ferror(f)) {
        xvga_src_fclose(f);
        return NULL;
    }
    debugmsg(" %s(%d)  : no error header read]\n", "rcpcx.c", 373);
    if (header.manufacturer == 10 && header.version == 5) {
        *w = header.xmax - header.xmin + 1;
        *h = header.ymax - header.ymin + 1;
        debugmsg(" %s(%d)  : size %d,%d\n", "rcpcx.c", 378, *w, *h);
        if ((buf = malloc((*w + 10) * (*h + 2))) == NULL) {
            xvga_src_fclose(f);
            return NULL;
        }
        image_bytes = header.bytes_per_line;
        debugmsg(" %s(%d)  : unpacking size %d,%d\n", "rcpcx.c", 384, *w, *h);
        unpack_pcc_file_buffer(f, buf, *w, *h);
        debugmsg(" %s(%d)  : unpacking size %d,%d done\n", "rcpcx.c", 386, *w, *h);
    }
    debugmsg(" %s(%d)  : closing\n", "rcpcx.c", 389, *w, *h);
    xvga_src_fclose(f);
    return buf;
}

/* 0x23a06. A whole file into a new buffer, screen_w bytes longer; line 404 is the game's. Two more
   register parameters that are never read: the game saves ECX/ESI/EDI but not EDX/EBX, which it
   uses (0x23a35, 0x23a58), so EDX and EBX are parameter registers. Their types are SPECULATIVE
   (load_pcc_file_buffer's). */
char *create_pcc_buffer(char *name, int *w, int *h)
{
    FILE *f;
    char *buf;
    long len;

    if ((f = xvga_src_fopen(name)) == NULL) {
        rc_error("%s(%d) : file <%s> could not open", "rcpcx.c", 404, name);
        return NULL;
    }
    len = xvga_src_filelength(f);
    if ((buf = malloc(len + screen_w)) == NULL) {
        xvga_src_fclose(f);
        return NULL;
    }
    fread(buf, 1, len, f);
    if (ferror(f)) {
        xvga_src_fclose(f);
        return NULL;
    }
    xvga_src_fclose(f);
    return buf;
}

/* 0x23a77. A PCC file into an existing w x h buffer; line 435 is the game's. The size message
   passes no file and line, so its %s takes w (the game's own bug). */
int load_pcc_file_buffer2(char *name, char *buf, int w, int h)
{
    FILE *f;

    if ((f = xvga_src_fopen(name)) == NULL) {
        rc_error("%s(%d) : file <%s> could not open", "rcpcx.c", 435, name);
        return 1000;
    }
    fread(&header, 128, 1, f);
    if (ferror(f)) {
        xvga_src_fclose(f);
        return 1001;
    }
    if (header.manufacturer == 10 && header.version == 5) {
        image_bytes = header.bytes_per_line;
        if (header.xmax - header.xmin + 1 > w || h < header.ymax - header.ymin + 1)
            rc_error("%s(%d) : load_pcc_file_buffer2 pcx is groter dan :%d,%d", w, h);
        UNPACK_PCC_FILE_BUFFER2(f, buf, w, h);
    }
    xvga_src_fclose(f);
    return 0;
}

/* 0x23b68. A PCC file onto the screen buffer at (x, y), -1 centring; line 469 is the game's. */
int load_pcc_file(char *name, int x, int y)
{
    FILE *f;

    if ((f = xvga_src_fopen(name)) == NULL) {
        rc_error("%s(%d) : file <%s> could not open", "rcpcx.c", 469, name);
        return 1000;
    }
    fread(&header, 128, 1, f);
    if (ferror(f)) {
        xvga_src_fclose(f);
        return 1001;
    }
    if (header.manufacturer == 10 && header.version == 5) {
        width = header.xmax - header.xmin;
        depth = header.ymax - header.ymin + 1;
        if (x == -1)
            x = (screen_w - width) / 2;
        if (y == -1)
            y = (screen_h - depth) / 2;
        image_bytes = header.bytes_per_line;
        UNPACK_PCC_FILE_SCREEN(f, x, y);
    }
    xvga_src_fclose(f);
    return 0;
}

/* ---- 0x23c7a -------------------------------------------------------------------------------- */

/* The two calls that bracket the PCX write are WINLIB mouse.c's set_bk_mouse (puts the background
   back: the cursor disappears) and get_bk_mouse (saves it and draws the cursor again), RRR's
   variants in the `unknown` row 0x295bb-0x29854; REKEN's SET_MOUSE_OFF/SET_MOUSE_ON call its
   set_bk_mouse_/get_bk_mouse_ where RRR's call these (src/lib/mouse.c, rrr_names.txt). */

/* A register call (REKEN `save_pcx_file_`, no stack parameters read, `ret` with no byte count).
   The five pushes at 0x23c8c-0x23ca1 are Fastgraph's, right to left, so the source order is
   fg_makepcx(0, screen_w - 1, 0, screen_h - 1, name) exactly as main.c's make_screenshot 0x1075a spells
   it, and `add esp,0x14` (20 bytes) says __cdecl. Its one caller is 0x1f139 (WINLIB, E8 scan). */
int save_pcx_file(char *name)
{
    if (mouse_on)
        set_bk_mouse();
    fg_makepcx(0, screen_w - 1, 0, screen_h - 1, name);
    if (mouse_on)
        get_bk_mouse();
    return 0;
}

/* ---- 0x23cbe -------------------------------------------------------------------------------- */

/* The same with Fastgraph MAKEGIF.ASM (public _fg_makegif 0x322bb, `push ebp; mov ebp,esp;
   sub esp,0x6c`, five pushed arguments and `add esp,0x14` at our call site); no E8 call to it. */
int save_gif_file(char *name)
{
    fg_makegif(0, screen_w - 1, 0, screen_h - 1, name);
    return 0;
}

/* 0x23ce4. One pixel of the screen buffer; buf is not read. */
int get_pixel_xy(unsigned char *buf, int x, int y)
{
    return screen_buf[y * screen_w + x];
}

/* 0x23cfb. The run length at (x, y): equal pixels to the right, at most max and 63, at least 1.
   Three parameters: it saves ECX (0x23cfb), so ECX is not one. Its exits jump into load_pcc_file_buffer's epilogue (0x239fe). */
int get_pakket(int x, int y, int max)
{
    int n = 0;

    if (x < width)
        while (get_pixel_xy(screen_buf, x + n, y) == get_pixel_xy(screen_buf, x + n + 1, y)
               && n < max && n < 63)
            n++;
    if (!n)
        return 1;
    return n;
}

/* 0x23d5f. Screen row y PCX-packed to f; only pixels of 0xc0 and up are run-length coded. */
unsigned write_pcx_line(FILE *f, int y)
{
    unsigned i = 0;
    int n;
    unsigned char cnt;
    unsigned char c;

    do {
        c = get_pixel_xy(screen_buf, i, y);
        if ((c & 0xc0) == 0xc0) {
            n = get_pakket(i, y, image_bytes - i);
            cnt = n | 0xc0;
            fwrite(&cnt, 1, 1, f);
            fwrite(&c, 1, 1, f);
            i += n;
        } else {
            fwrite(&c, 1, 1, f);
            i++;
        }
    } while (i < image_bytes);
    return i;
}

/* 0x23de8 */
int pack_pcx_file(FILE *f)
{
    int y;

    for (y = 0; y < depth; y++)
        write_pcx_line(f, y);
    return 0;
}

/* 0x23e09. The screen as a PCX file, with the header of P0.PCX and the current DAC palette. */
int special_save_pcx_file(char *name)
{
    unsigned char marker = 12;
    FILE *f;
    int i;

    width = screen_w;
    depth = screen_h;
    if ((f = fopen("p0.pcx", "rb")) == NULL)
        return 1000;
    fread(&header, 128, 1, f);
    GET_VGA_PALETTE(palette, 256);
    for (i = 0; i < 768; i++)
        palette[i] <<= 2;
    image_bytes = header.bytes_per_line;
    fclose(f);
    if ((f = fopen(name, "wb")) == NULL)
        return 1000;
    fwrite(&header, 128, 1, f);
    pack_pcx_file(f);
    fwrite(&marker, 1, 1, f);
    fwrite(palette, 1, 768, f);
    fclose(f);
    return 0;
}
