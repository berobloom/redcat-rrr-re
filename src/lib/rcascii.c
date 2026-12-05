/* src/lib/rcascii.c - WINLIB rcascii.c (REKEN's and RKLEUR's debug info name it C:\PROTMOD\WINLIB\
   mgl2\fg2\rcascii.c): clipping, transparent blits, the ASCII tile font and its text routines, and
   the tiled windows (WN_SET). All of RRR.EXE's 0x23efe-0x25a11, 34 functions, in RKLEUR's order:
   get_ascii_fg_color_ 0x23efe ... WN_SET 0x25966 (rrr_names.txt).

   CONFIRMED: the function names from RKLEUR's rcascii.c (same order, and the bytes of most rows equal
   apart from fixups); the globals from REKEN's copies (reverse-engineering/tools/slotmap.py) and
   RKLEUR's. RRR's _DATA run (0x60078, 0x4c bytes) has RKLEUR's order and sizes, not REKEN's (8 bytes
   fewer before _wn_sorts there), and is defined here; the BSS globals stay extern.
   Status 2026-12-05: 34 of 34 MATCH. pixel_write_text_ (LAYOUT 2026-12-03) matched once
   write_buffer_text_xysize_, whose epilogue it shares, was written. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void rc_error(char *fmt, ...);                       /* 0x1be78 */
extern FILE *xvga_src_fopen(char *name);                    /* 0x22c71, fileio.c */
extern void __cdecl trans_cpy(char *dst, char *src, int w, int h, int skip, int pitch);  /* 0x32c78, cpy.asm */
extern void __cdecl fg_vbpaste(int x1, int x2, int y1, int y2, int x, int y);  /* 0x26ef4, Fastgraph */
extern void xvga_do_screen_update(void);    /* 0x1f604, rctools.c */
extern void xvga_store_screen(void);        /* 0x1f3dc, rctools.c */
extern void xvga_restore_screen(void);      /* 0x1f367, rctools.c */
extern void set_bk_mouse(void);             /* 0x29790, mouse.c */
extern void get_bk_mouse(void);             /* 0x297c1, mouse.c */

/* One window style of wn_sorts: tile numbers into ascii_set. */
typedef struct {
    short corner[4];  /* +0x00: top left, top right, bottom left, bottom right */
    short top[2];     /* +0x08, alternating along the top edge */
    short bottom[2];  /* +0x0c */
    short left[2];    /* +0x10 */
    short right[2];   /* +0x14 */
    short fill[3];    /* +0x18 */
} wn_sort;            /* 0x1e (load_wn_set_ 0x25492 `imul edx,eax,0x1e`) */

typedef struct {
    short x;          /* +0, in tiles */
    short y;          /* +2 */
    short h;          /* +4 */
    short w;          /* +6 */
    short sort;       /* +8, index into wn_sorts */
} wn_t;

/* An ASCII tile set. load_ascii_set_ opens `name` and reads used[], xsize, ysize, fg, bk, then the
   tiles; SET_CURRENT_ASCII_SET copies img[] into ascii_set[]. */
typedef struct {
    char  name[20];   /* +0x000 (load_ascii_set_ 0x24aa8 opens the set's own address) */
    char *img[256];   /* +0x014 */
    short fg;         /* +0x414 */
    short bk;         /* +0x416 */
    short xsize;      /* +0x418 */
    short ysize;      /* +0x41a */
    char  f41c;
    char  used[256];  /* +0x41d */
} ascii_set_hdr;

extern short screen_w, screen_h;            /* 0x7f95e, 0x7f962 (REKEN _scr_x_size/_scr_y_size) */
extern char *screen_buf;                    /* 0x7f954 (REKEN _xvga_screen) */
extern char *xvga_buffer_screen;            /* 0x7f94c, rctools.c */
extern int   clip_tx, clip_ty, clip_bx, clip_by;  /* 0x80484-0x80490 */
extern short ascii_bk_color, ascii_fg_color;      /* 0x804b4, 0x804b6 */
extern int   mouse_on;                      /* 0x80cf8 */
/* rcascii.c's _DATA, 0x60078-0x600c4 (RKLEUR's 2:0x081bc, 0x4c bytes, same order). */
short ascii_y_offset = 0;                   /* 0x60078 */
short current_ascii_set_set = 0;            /* 0x6007a */
ascii_set_hdr *xvga_current_set_ptr = NULL; /* 0x6007c */
int   clipping_on = 0;                      /* 0x60080 */
int   clip_limit_set = 0;                   /* 0x60084 */
wn_sort wn_sorts[2] = {                     /* 0x60088 */
    {{15, 16, 17, 18}, {19, 19}, {20, 20}, {21, 21}, {22, 22}, {23, 23, 23}},
    {{24, 25, 26, 27}, {28, 29}, {30, 31}, {127, 128}, {129, 130}, {131, 132, 133}}
};
extern char *ascii_set[256];                /* 0x80044 */
extern char  empty_char[64];                /* 0x80444 */
extern int   gcx, gcy;                      /* 0x80494, 0x80498: text cursor, in characters */
extern int   pixel_offx, pixel_offy;        /* 0x8049c, 0x804a0 */
extern int   xvga_ascii_ysize;              /* 0x804a4 */
extern int   current_screen_height;         /* 0x804a8, in tiles */
extern int   current_screen_width;          /* 0x804ac */
extern int   xvga_ascii_xsize;              /* 0x804b0 */

void blt_char(char *dst, char *img, int x, int y, int xs, int ys);

/* 0x23efe */
short get_ascii_fg_color(void)
{
    return ascii_fg_color;
}

/* 0x23f05 */
short get_ascii_bk_color(void)
{
    return ascii_bk_color;
}

/* 0x23f0c */
void get_clipping_limit(int *tx, int *ty, int *bx, int *by)
{
    *tx = clip_tx;
    *ty = clip_ty;
    *bx = clip_bx;
    *by = clip_by;
}

/* 0x23f2c. Lines 67-76 are the game's. */
void set_clipping_limit(int tx, int ty, int bx, int by)
{
    if (tx < 0 || tx > bx)
        rc_error(" %s(%d) : illegal clipping limit top x.", "rcascii.c", 67);
    if (ty < 0 || ty > by)
        rc_error(" %s(%d) : illegal clipping limit top y.", "rcascii.c", 70);
    if (bx > screen_w)
        rc_error(" %s(%d) : illegal clipping limit bottom x.", "rcascii.c", 73);
    if (by > screen_h)
        rc_error(" %s(%d) : illegal clipping limit bottom y.", "rcascii.c", 76);
    clip_limit_set = 1;
    clip_tx = tx;
    clip_ty = ty;
    clip_bx = bx;
    clip_by = by;
}

/* 0x23fc9 */
void set_clipping_toggle(int on)
{
    clipping_on = on;
    if (on && !clip_limit_set)
        set_clipping_limit(0, 0, screen_w, screen_h);
}

/* 0x23ff9 */
int get_clipping_toggle(void)
{
    return clipping_on;
}

/* 0x23fff. A rectangle of the background buffer back onto the screen buffer and the display;
   lines 154-175 are the game's. */
void restore_blt_char(int x, int y, int xs, int ys)
{
    int offset = x + y * screen_w;

    if (clipping_on) {
        if (x + xs < clip_tx || x > clip_bx || y + ys < clip_ty || y > clip_by)
            return;
        if (x < clip_tx)
            x = clip_tx;
        if (y < clip_ty)
            y = clip_ty;
        if (x + xs > clip_bx) {
            xs = clip_bx - x;
            if (xs <= 0)
                return;
        }
        if (y + ys > clip_by) {
            ys = clip_by - y;
            if (ys <= 0)
                return;
        }
        offset = y * screen_w + x;
        trans_cpy(screen_buf + offset, xvga_buffer_screen + offset, xs, ys, screen_w - xs, screen_w);
        fg_vbpaste(x, x + xs - 1, y, y + ys - 1, x, y + ys - 1);
        return;
    }
    if (ys <= 0)
        rc_error(" %s(%d) : negative y size %d\n", "rcascii.c", 154, ys);
    if (xs <= 0)
        rc_error(" %s(%d) : negative x size %d\n", "rcascii.c", 157, xs);
    if (x < 0)
        rc_error(" %s(%d) : negative x coord %d\n", "rcascii.c", 160, x);
    if (x > screen_w)
        rc_error(" %s(%d) : x coord overflow %d\n", "rcascii.c", 163, x);
    if (x + xs > screen_w)
        rc_error(" %s(%d) : x + xs coord overflow %d\n", "rcascii.c", 166, x + xs);
    if (y + ys > screen_h)
        rc_error(" %s(%d) : y + ys  coord overflow %d\n", "rcascii.c", 169, y + ys);
    if (y > screen_h)
        rc_error(" %s(%d) : y coord overflow %d\n", "rcascii.c", 172, y);
    if (y < 0)
        rc_error(" %s(%d) : negative y coord %d\n", "rcascii.c", 175, y);
    trans_cpy(screen_buf + offset, xvga_buffer_screen + offset, xs, ys, screen_w - xs, screen_w);
    fg_vbpaste(x, x + xs - 1, y, y + ys - 1, x, y + ys - 1);
}

/* 0x24228. A whole screen from src to the screen buffer, then to the display. */
void set_screen(char *src)
{
    memcpy(screen_buf, src, screen_w * screen_h);
    xvga_do_screen_update();
}

/* 0x2425d. An image into dst (the screen buffer) with colour 0 transparent, then to the display;
   lines 269-287 are the game's. */
void blt_char(char *dst, char *img, int x, int y, int xs, int ys)
{
    int offset = x + y * screen_w;
    int skip;
    int d;

    if (clipping_on) {
        skip = 0;
        if (x + xs < clip_tx || x > clip_bx || y + ys < clip_ty || y > clip_by)
            return;
        if (y < clip_ty) {
            d = clip_ty - y;
            img += xs * d;
            ys -= d;
            y = clip_ty;
            if (ys <= 0)
                return;
        }
        if (y + ys > clip_by) {
            ys = clip_by - y;
            if (ys <= 0)
                return;
        }
        if (x < clip_tx) {
            skip = clip_tx - x;
            x = clip_tx;
            xs -= skip;
            img += skip;
            if (xs <= 0)
                return;
        }
        if (x + xs > clip_bx) {
            d = clip_bx - x;
            skip = xs - d;
            xs = d;
            if (xs <= 0)
                return;
        }
        offset = x + y * screen_w;
        trans_cpy(dst + offset, img, xs, ys, skip, screen_w);
        fg_vbpaste(x, x + xs - 1, y, y + ys - 1, x, y + ys - 1);
        return;
    }
    if (ys <= 0)
        rc_error(" %s(%d) : negative y size %d\n", "rcascii.c", 269, ys);
    if (xs <= 0)
        rc_error(" %s(%d) : negative x size %d\n", "rcascii.c", 272, xs);
    if (x < 0)
        rc_error(" %s(%d) : negative x coord %d\n", "rcascii.c", 275, x);
    if (x >= screen_w)
        rc_error(" %s(%d) : x coord overflow %d\n", "rcascii.c", 278, x);
    if (x + xs > screen_w)
        rc_error(" %s(%d) : x + xs coord overflow %d\n", "rcascii.c", 281, x + xs);
    if (y + ys > screen_h)
        rc_error(" %s(%d) : y + ys  coord overflow %d\n", "rcascii.c", 284, y + ys);
    if (y < 0)
        rc_error(" %s(%d) : negative y coord %d\n", "rcascii.c", 287, y);
    trans_cpy(dst + offset, img, xs, ys, 0, screen_w);
    fg_vbpaste(x, x + xs - 1, y, y + ys - 1, x, y + ys - 1);
}

/* 0x244a0. blt_char_ without the display update; lines 375-393 are the game's. */
void buffer_blt_char(char *dst, char *img, int x, int y, int xs, int ys)
{
    int offset = x + y * screen_w;
    int skip;
    int d;

    if (clipping_on) {
        skip = 0;
        if (x + xs < clip_tx || x > clip_bx || y + ys < clip_ty || y > clip_by)
            return;
        if (y < clip_ty) {
            d = clip_ty - y;
            img += xs * d;
            ys -= d;
            y = clip_ty;
            if (ys <= 0)
                return;
        }
        if (y + ys > clip_by) {
            ys = clip_by - y;
            if (ys <= 0)
                return;
        }
        if (x < clip_tx) {
            skip = clip_tx - x;
            x = clip_tx;
            xs -= skip;
            img += skip;
            if (xs <= 0)
                return;
        }
        if (x + xs > clip_bx) {
            d = clip_bx - x;
            skip = xs - d;
            xs = d;
            if (xs <= 0)
                return;
        }
        offset = x + y * screen_w;
        trans_cpy(dst + offset, img, xs, ys, skip, screen_w);
        return;
    }
    if (ys <= 0)
        rc_error(" %s(%d) : negative y size %d\n", "rcascii.c", 375, ys);
    if (xs <= 0)
        rc_error(" %s(%d) : negative x size %d\n", "rcascii.c", 378, xs);
    if (x < 0)
        rc_error(" %s(%d) : negative x coord %d\n", "rcascii.c", 381, x);
    if (x >= screen_w)
        rc_error(" %s(%d) : x coord overflow %d\n", "rcascii.c", 384, x);
    if (x + xs > screen_w)
        rc_error(" %s(%d) : x + xs coord overflow %d\n", "rcascii.c", 387, x + xs);
    if (y + ys > screen_h)
        rc_error(" %s(%d) : y + ys  coord overflow %d\n", "rcascii.c", 390, y + ys);
    if (y < 0)
        rc_error(" %s(%d) : negative y coord %d\n", "rcascii.c", 393, y);
    trans_cpy(dst + offset, img, xs, ys, 0, screen_w);
}

/* 0x246af */
ascii_set_hdr *get_current_ascii_set(void)
{
    return xvga_current_set_ptr;
}

/* 0x246b5. Lines 430-450 are the game's. */
void __pascal SET_CURRENT_ASCII_SET(ascii_set_hdr *set)
{
    short n = 0;
    short i;

    if (set == xvga_current_set_ptr)
        return;
    if (xvga_current_set_ptr) {
        xvga_current_set_ptr->fg = ascii_fg_color;
        xvga_current_set_ptr->bk = ascii_bk_color;
    }
    if (!set)
        rc_error("%s(%d) : trying to set NULL pointer ascii sets won't get you anywhere", "rcascii.c", 430);
    for (i = 0; i < 255; i++) {
        if (!set->used[i])
            ascii_set[i] = NULL;
        else {
            if (!set->img[i])
                rc_error("%s(%d) : this value should not be NULL, ascii %d", "rcascii.c", 441, i);
            n++;
            ascii_set[i] = set->img[i];
        }
    }
    if (!n)
        rc_error("%s(%d) : ascii set appears to have no (allocated) characters", "rcascii.c", 450);
    xvga_current_set_ptr = set;
    xvga_ascii_xsize = set->xsize;
    xvga_ascii_ysize = set->ysize;
    ascii_fg_color = set->fg;
    ascii_bk_color = set->bk;
    current_screen_width = screen_w / xvga_ascii_xsize;
    current_screen_height = screen_h / xvga_ascii_ysize;
    current_ascii_set_set = 1;
}

/* 0x2480a. Line 473 is the game's. */
short allocate_ascii_set(ascii_set_hdr *set)
{
    short i;

    if (!set)
        rc_error("%s(%d) : trying to allocate a NULL pointer ascii sets won't get you anywhere", "rcascii.c", 473);
    for (i = 0; i < 255; i++)
        if (set->used[i])
            if ((set->img[i] = malloc(set->xsize * set->ysize)) == NULL)
                return 2000;
    return 0;
}

/* 0x24879. Recolours every tile's foreground pixels; line 501 is the game's. */
void __pascal SET_ASCII_FG_COLOR(short c)
{
    short i;
    int x, y;
    char *p;

    if (ascii_fg_color < 0 || ascii_fg_color == c)
        return;
    if (c < 0 || c >= 255)
        rc_error("%s(%d) : trying to set the fore ground color to impossible values is no good %d", "rcascii.c", 501, c);
    for (i = 0; i < 255; i++)
        if (xvga_current_set_ptr->used[i])
            for (y = 0; y < xvga_ascii_ysize; y++)
                for (x = 0; x < xvga_ascii_xsize; x++) {
                    p = &ascii_set[i][y * xvga_ascii_xsize + x];
                    if (*p == (char)ascii_fg_color)
                        *p = c;
                }
    ascii_fg_color = c;
    xvga_current_set_ptr->fg = c;
}

/* 0x24942. Line 532 is the game's. */
void __pascal SET_ASCII_BK_COLOR(short c)
{
    short i;
    int x, y;
    char *p;

    if (ascii_bk_color < 0 || ascii_bk_color == c)
        return;
    if (c < 0 || c > 255)
        rc_error("%s(%d) : trying to set the background color to impossible values is no good %d", "rcascii.c", 532, c);
    for (i = 0; i < 255; i++)
        if (xvga_current_set_ptr->used[i])
            for (y = 0; y < xvga_ascii_ysize; y++)
                for (x = 0; x < xvga_ascii_xsize; x++) {
                    p = &ascii_set[i][y * xvga_ascii_xsize + x];
                    if (*p == (char)ascii_bk_color)
                        *p = c;
                }
    ascii_bk_color = c;
    xvga_current_set_ptr->bk = c;
}

/* 0x24a0b. Every pixel of colour from becomes to; line 570 is the game's. Indexed twice, not
   through a pointer as in SET_ASCII_FG_COLOR (with `p` the set pointer goes to EAX, 3 rows). */
void __pascal SET_ASCII_COLOR(short from, short to)
{
    short i;
    int x, y;

    if (to < 0 || to > 255)
        rc_error("%s(%d) : trying to set the fore ground color to impossible values is no good %d", "rcascii.c", 570, to);
    for (i = 0; i < 255; i++)
        if (xvga_current_set_ptr->used[i])
            for (y = 0; y < xvga_ascii_ysize; y++)
                for (x = 0; x < xvga_ascii_xsize; x++) {
                    if (ascii_set[i][y * xvga_ascii_xsize + x] == (char)from)
                        ascii_set[i][y * xvga_ascii_xsize + x] = to;
                }
}

/* 0x24a9a. Lines 598-637 are the game's. */
short load_ascii_set(ascii_set_hdr *set)
{
    char buf[1600];
    short i;
    FILE *f;

    if ((f = xvga_src_fopen(set->name)) == NULL) {
        rc_error("%s(%d) : could not open <%s>.", "rcascii.c", 598, set->name);
        return 1000;
    }
    memset(set->used, 0, 256);
    fread(set->used, 1, 256, f);
    fread(&set->xsize, 1, 2, f);
    fread(&set->ysize, 1, 2, f);
    fread(&set->fg, 1, 2, f);
    fread(&set->bk, 1, 2, f);
    if (ferror(f))
        rc_error("%s(%d) : read/write error for <%s>.", "rcascii.c", 612, set->name);
    if (set->xsize < 0 || set->xsize > 100)
        rc_error("%s(%d) : ascii X size out of bounds <%s>.", "rcascii.c", 615, set->name);
    if (set->ysize < 0 || set->ysize > 100)
        rc_error("%s(%d) : ascii Y size out of bounds <%s>.", "rcascii.c", 618, set->name);
    if (allocate_ascii_set(set)) {
        rc_error("%s(%d) : memory overflow for <%s>.", "rcascii.c", 624, set->name);
        return 2000;
    }
    for (i = 0; i < 255; i++) {
        if (!set->used[i])
            fread(buf, set->xsize * set->ysize, 1, f);
        else {
            fread(set->img[i], set->xsize * set->ysize, 1, f);
            if (ferror(f)) {
                rc_error("%s(%d) : read/write error for <%s>.", "rcascii.c", 637, set->name);
                return 1001;
            }
        }
    }
    return 0;
}

/* 0x24cb3 */
void __pascal G_WRITE_TEXT2(char *s)
{
    while (*s) {
        switch (*s) {
        case 10:
            s++;
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
            break;
        case 9:
            gcx++;
            s++;
            break;
        default:
            if (ascii_set[(unsigned char)*s])
                blt_char(screen_buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
                           ascii_y_offset + xvga_ascii_ysize * gcy, xvga_ascii_xsize,
                           xvga_ascii_ysize);
            else
                s++;
            gcx++;
            break;
        }
        if (gcx * xvga_ascii_xsize > screen_w) {
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
        }
    }
}

/* 0x24dbe. G_WRITE_TEXT2 at a pixel offset. */
void pixel_write_text(char *s)
{
    while (*s) {
        switch (*s) {
        case 10:
            s++;
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
            break;
        case 9:
            gcx++;
            s++;
            break;
        default:
            if (ascii_set[(unsigned char)*s])
                blt_char(screen_buf, ascii_set[(unsigned char)*s++],
                           pixel_offx + gcx * xvga_ascii_xsize,
                           xvga_ascii_ysize * gcy + ascii_y_offset + pixel_offy, xvga_ascii_xsize,
                           xvga_ascii_ysize);
            else
                s++;
            gcx++;
            break;
        }
        if (gcx * xvga_ascii_xsize > screen_w) {
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
        }
    }
}

/* 0x24ed7. G_WRITE_TEXT2 into another buffer. */
void g_write_buffer_text(char *buf, char *s)
{
    while (*s) {
        switch (*s) {
        case 10:
            s++;
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
            break;
        case 9:
            gcx++;
            s++;
            break;
        default:
            if (ascii_set[(unsigned char)*s])
                blt_char(buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
                           ascii_y_offset + xvga_ascii_ysize * gcy, xvga_ascii_xsize,
                           xvga_ascii_ysize);
            else
                s++;
            gcx++;
            break;
        }
        if (gcx * xvga_ascii_xsize > screen_w) {
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
        }
    }
}

/* 0x24fe3. Text into a w x h buffer at (x, y), w also the pitch. */
void write_buffer_text_xysize(char *buf, int x, int y, int w, int h, char *s)
{
    int cx = 0;
    int cy = 0;
    buf = buf + x + y * w;
    while (*s) {
        switch (*s) {
        case 10:
            s++;
            cy++;
            if (xvga_ascii_ysize * cy > h)
                cy--;
            cx = 0;
            break;
        case 9:
            cx++;
            s++;
            break;
        default:
            if (ascii_set[(unsigned char)*s])
                trans_cpy(buf + xvga_ascii_xsize * cx + xvga_ascii_ysize * cy * w,
                          ascii_set[(unsigned char)*s++], xvga_ascii_xsize, xvga_ascii_ysize, 0, w);
            else
                s++;
            cx++;
            break;
        }
        if (xvga_ascii_xsize * cx > w) {
            cy++;
            if (xvga_ascii_ysize * cy > h)
                cy--;
            cx = 0;
        }
    }
}

/* 0x250aa */
void __pascal G_WRITE_TEXT3(char *s)
{
    G_WRITE_TEXT2(s);
}

/* 0x250b6. One word: stops at a tab, a newline or a space. */
void __pascal G_WRITE_WORD(char *s)
{
    while (*s) {
        switch (*s) {
        case 9:
        case 10:
        case ' ':
            return;
        }
        if (ascii_set[(unsigned char)*s])
            blt_char(screen_buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
                       xvga_ascii_ysize * gcy, xvga_ascii_xsize, xvga_ascii_ysize);
        else
            s++;
        gcx++;
        if (gcx * xvga_ascii_xsize > screen_w) {
            gcy++;
            if (xvga_ascii_ysize * gcy > screen_h)
                gcy--;
            gcx = 0;
        }
    }
}

/* 0x25180. The whole screen in 8x8 blocks of one colour. */
void __pascal G_CLEAR_SCREEN(short colour)
{
    int y, x;

    memset(empty_char, colour, 64);
    for (y = 0; y < screen_h / 8; y++)
        for (x = 0; x < screen_w / 8; x++)
            blt_char(screen_buf, empty_char, x * 8, y * 8, 8, 8);
}

/* 0x25212 */
void __pascal G_CLEAR_LINE(short line, short colour)
{
    int x;

    memset(empty_char, colour, 64);
    for (x = 0; x < screen_w / 8; x++)
        blt_char(screen_buf, empty_char, x * 8, line * 8, 8, 8);
}

/* 0x2526c. A row of stone tiles 131-133, staggered by (line + x) % 3. */
void __pascal G_CLEAR_STONE_LINE(short line, short x0, short n)
{
    int x;

    for (x = x0; x < x0 + n; x++)
        blt_char(screen_buf, ascii_set[131 + (line + x) % 3], xvga_ascii_xsize * x,
                   xvga_ascii_ysize * line, xvga_ascii_xsize, xvga_ascii_ysize);
}

/* 0x252cf. A rectangle of spaces. */
void __pascal G_CLEAR_SLOT(short x1, short y1, short x2, short y2)
{
    int x, y;

    for (y = y1; y < y2; y++)
        for (x = x1; x < x2; x++)
            blt_char(screen_buf, ascii_set[' '], xvga_ascii_xsize * x, xvga_ascii_ysize * y,
                       xvga_ascii_xsize, xvga_ascii_ysize);
}

/* 0x25326 */
void __pascal G_CLEAR_STONE_SLOT(short x1, short y1, short x2, short y2)
{
    int x, y;

    for (y = y1; y < y2; y++)
        for (x = x1; x < x2; x++)
            blt_char(screen_buf, ascii_set[131 + (x + y) % 3], xvga_ascii_xsize * x,
                       xvga_ascii_ysize * y, xvga_ascii_xsize, xvga_ascii_ysize);
}

/* 0x2539b. Line 954 is the game's. */
void __pascal G_SET_TEXTPOSITION(short x, short y)
{
    if (!current_ascii_set_set)
        rc_error(" %s(%d) : no current ascii set.", "rcascii.c", 954);
    gcx = x;
    gcy = y;
}

/* 0x253d3. Line 964 is the game's. */
void pixel_set_textposition(short x, short y)
{
    if (!current_ascii_set_set)
        rc_error(" %s(%d) : no current ascii set.", "rcascii.c", 964);
    gcx = x / xvga_ascii_xsize;
    gcy = y / xvga_ascii_ysize;
    pixel_offx = x % xvga_ascii_xsize;
    pixel_offy = y % xvga_ascii_ysize;
}

/* 0x25464. Reads the tiles of window style n from a file, in wn_sort's own order except that the
   right edge comes before the left one; 1000 if the file does not open. CONFIRMED (MATCH): the six
   counters' declaration order is all that decides their stack slots, and only `c, f, a, b, e, d` (a
   = corner loop .. f = fill loop) gives the game's [esp+8]/[esp+4]/[esp]/[esp+0x14]/[esp+0x10]/
   [esp+0xc]: 483 of the 720 orders scored, every other one 8 rows or more (.work/pi/rcascii/lw.out,
   lw2.out). */
int load_wn_set(char *name, short n)
{
    FILE *fp;
    short c, f, a, b, e, d;

    fp = fopen(name, "rb");
    if (fp == NULL)
        return 1000;
    for (a = 0; a < 4; a++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].corner[a]], 64, 1, fp);
    for (b = 0; b < 2; b++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].top[b]], 64, 1, fp);
    for (c = 0; c < 2; c++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].bottom[c]], 64, 1, fp);
    for (d = 0; d < 2; d++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].right[d]], 64, 1, fp);
    for (e = 0; e < 2; e++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].left[e]], 64, 1, fp);
    for (f = 0; f < 3; f++)
        fread(xvga_current_set_ptr->img[wn_sorts[n].fill[f]], 64, 1, fp);
    fclose(fp);
    return 0;
}

/* 0x2561f. Draws window style `sort` over the tile rectangle (x1, y1)-(x2, y2), edges included.
   CONFIRMED (MATCH), a Davilex bug kept: the left/right edge loop picks its tile with the top/bottom
   loop's finished `i` (0x256e6 `movsx edx,si` then `idiv` by 2), not with its own `j`, so each side
   edge repeats one tile where top and bottom alternate two. Written with `j` it costs 131 rows (the
   compiler then frees ESI and keeps j there, not on the stack at [esp+4]). */
void __pascal RAW_WN_SET(short sort, short x1, short y1, short x2, short y2)
{
    short i, j;

    for (i = x1 + 1; i <= x2 - 1; i++) {
        blt_char(screen_buf, ascii_set[wn_sorts[sort].top[i % 2]], xvga_ascii_xsize * i,
                   y1 * xvga_ascii_ysize, xvga_ascii_xsize, xvga_ascii_ysize);
        blt_char(screen_buf, ascii_set[wn_sorts[sort].bottom[i % 2]], xvga_ascii_xsize * i,
                   y2 * xvga_ascii_ysize, xvga_ascii_xsize, xvga_ascii_ysize);
    }
    for (j = y1 + 1; j <= y2 - 1; j++) {
        blt_char(screen_buf, ascii_set[wn_sorts[sort].left[i % 2]], x1 * xvga_ascii_xsize,
                   xvga_ascii_ysize * j, xvga_ascii_xsize, xvga_ascii_ysize);
        blt_char(screen_buf, ascii_set[wn_sorts[sort].right[i % 2]], x2 * xvga_ascii_xsize,
                   xvga_ascii_ysize * j, xvga_ascii_xsize, xvga_ascii_ysize);
    }
    blt_char(screen_buf, ascii_set[wn_sorts[sort].corner[0]], x1 * xvga_ascii_xsize,
               xvga_ascii_ysize * y1, xvga_ascii_xsize, xvga_ascii_ysize);
    blt_char(screen_buf, ascii_set[wn_sorts[sort].corner[1]], xvga_ascii_xsize * x2,
               xvga_ascii_ysize * y1, xvga_ascii_xsize, xvga_ascii_ysize);
    blt_char(screen_buf, ascii_set[wn_sorts[sort].corner[2]], x1 * xvga_ascii_xsize,
               xvga_ascii_ysize * y2, xvga_ascii_xsize, xvga_ascii_ysize);
    blt_char(screen_buf, ascii_set[wn_sorts[sort].corner[3]], xvga_ascii_xsize * x2,
               xvga_ascii_ysize * y2, xvga_ascii_xsize, xvga_ascii_ysize);
    for (j = y1 + 1; j <= y2 - 1; j++)
        for (i = x1 + 1; i <= x2 - 1; i++)
            blt_char(screen_buf, ascii_set[wn_sorts[sort].fill[(j * 2 % 5 + i * 7 % 4) % 3]],
                       xvga_ascii_xsize * i, xvga_ascii_ysize * j, xvga_ascii_xsize,
                       xvga_ascii_ysize);
}

/* 0x2593d. Puts back the screen WN_SET saved. */
void __pascal WN_UNSET(wn_t *w)
{
    if (mouse_on)
        set_bk_mouse();
    xvga_restore_screen();
    xvga_do_screen_update();
    if (mouse_on)
        get_bk_mouse();
}

/* 0x25966. Saves the screen and draws window w at (x, y); -1 centres it, -2 keeps w's own. */
void __pascal WN_SET(wn_t *w, short x, short y)
{
    if (mouse_on)
        set_bk_mouse();
    if (x == -1)
        w->x = (current_screen_width - w->w) / 2;
    else if (x != -2)
        w->x = x;
    if (y == -1)
        w->y = (current_screen_height - w->h) / 2;
    else if (y != -2)
        w->y = y;
    xvga_store_screen();
    RAW_WN_SET(w->sort, w->x, w->y, w->x + w->w - 1, w->y + w->h - 1);
    if (mouse_on)
        get_bk_mouse();
}
