/* src/lib/rcascii.c - WINLIB rcascii.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\
   rcascii.c): text in the ASCII tile font, and the tiled windows (WN_SET). The fifteen winlib rows of
   RRR.EXE's 0x24228-0x25a11 (reverse-engineering/analysis/rrr_libmap.tsv), in address order:
   set_screen_ 0x24228, G_WRITE_TEXT2 0x24cb3, pixel_write_text_ 0x24dbe, g_write_buffer_text_
   0x24ed7, G_WRITE_TEXT3 0x250aa, G_WRITE_WORD 0x250b6, G_CLEAR_SCREEN 0x25180, G_CLEAR_LINE
   0x25212, G_CLEAR_STONE_LINE 0x2526c, G_CLEAR_SLOT 0x252cf, G_CLEAR_STONE_SLOT 0x25326,
   load_wn_set_ 0x25464, RAW_WN_SET 0x2561f, WN_UNSET 0x2593d, WN_SET 0x25966.
   NOT IN THIS FILE: the davilex-diff rows 0x23f2c-0x23ff9, 0x2425d-0x24cb3 (blt_char_ =
   src/'s draw_frame 0x2425d, and the rest up to load_ascii_set_) and 0x2539b-0x25464, and the
   unknown rows 0x23ff9-0x24228 and 0x24fe3-0x250aa (REKEN's write_buffer_text_xysize_ by its
   place). RRR's own variants, out of scope per QUEUE Q7.

   CONFIRMED: every global and callee name, from REKEN's own copies of these fifteen functions
   (same bytes apart from fixups): reverse-engineering/tools/slotmap.py lines each RRR operand up with the
   REKEN symbol wdbg.py names in the same slot. The globals are extern here and named in
   rrr_names.txt; RRR's layout of the module's _DATA is not REKEN's (8 more bytes before
   _wn_sorts), so they are not defined here..
   Status 2026-12-03: 14 of 15 MATCH; pixel_write_text_ 0x24dbe is LAYOUT (its exit jumps into the
   epilogue of an out-of-scope davilex-diff function, src/nearmiss.txt). */

#include <stdio.h>
#include <string.h>

extern void draw_frame(void *dst, void *img, int x, int y, int w, int h);  /* 0x2425d, blt_char_ */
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

typedef struct {
    char  pad[0x14];
    char *img[1];     /* +0x14: one 64-byte tile per entry */
} ascii_set_hdr;

extern short screen_w, screen_h;            /* 0x7f95e, 0x7f962 (REKEN _scr_x_size/_scr_y_size) */
extern char *screen_buf;                    /* 0x7f954 (REKEN _xvga_screen) */
extern int   mouse_on;                      /* 0x80cf8 */
extern short ascii_y_offset;                /* 0x60078 */
extern ascii_set_hdr *xvga_current_set_ptr; /* 0x6007c */
extern wn_sort wn_sorts[];                  /* 0x60088 */
extern char *ascii_set[256];                /* 0x80044 */
extern char  empty_char[64];                /* 0x80444 */
extern int   gcx, gcy;                      /* 0x80494, 0x80498: text cursor, in characters */
extern int   pixel_offx, pixel_offy;        /* 0x8049c, 0x804a0 */
extern int   xvga_ascii_ysize;              /* 0x804a4 */
extern int   current_screen_height;         /* 0x804a8, in tiles */
extern int   current_screen_width;          /* 0x804ac */
extern int   xvga_ascii_xsize;              /* 0x804b0 */

/* 0x24228. A whole screen from src to the screen buffer, then to the display. */
void set_screen(char *src)
{
    memcpy(screen_buf, src, screen_w * screen_h);
    xvga_do_screen_update();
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
                draw_frame(screen_buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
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
                draw_frame(screen_buf, ascii_set[(unsigned char)*s++],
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
                draw_frame(buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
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
            draw_frame(screen_buf, ascii_set[(unsigned char)*s++], gcx * xvga_ascii_xsize,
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
            draw_frame(screen_buf, empty_char, x * 8, y * 8, 8, 8);
}

/* 0x25212 */
void __pascal G_CLEAR_LINE(short line, short colour)
{
    int x;

    memset(empty_char, colour, 64);
    for (x = 0; x < screen_w / 8; x++)
        draw_frame(screen_buf, empty_char, x * 8, line * 8, 8, 8);
}

/* 0x2526c. A row of stone tiles 131-133, staggered by (line + x) % 3. */
void __pascal G_CLEAR_STONE_LINE(short line, short x0, short n)
{
    int x;

    for (x = x0; x < x0 + n; x++)
        draw_frame(screen_buf, ascii_set[131 + (line + x) % 3], xvga_ascii_xsize * x,
                   xvga_ascii_ysize * line, xvga_ascii_xsize, xvga_ascii_ysize);
}

/* 0x252cf. A rectangle of spaces. */
void __pascal G_CLEAR_SLOT(short x1, short y1, short x2, short y2)
{
    int x, y;

    for (y = y1; y < y2; y++)
        for (x = x1; x < x2; x++)
            draw_frame(screen_buf, ascii_set[' '], xvga_ascii_xsize * x, xvga_ascii_ysize * y,
                       xvga_ascii_xsize, xvga_ascii_ysize);
}

/* 0x25326 */
void __pascal G_CLEAR_STONE_SLOT(short x1, short y1, short x2, short y2)
{
    int x, y;

    for (y = y1; y < y2; y++)
        for (x = x1; x < x2; x++)
            draw_frame(screen_buf, ascii_set[131 + (x + y) % 3], xvga_ascii_xsize * x,
                       xvga_ascii_ysize * y, xvga_ascii_xsize, xvga_ascii_ysize);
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
        draw_frame(screen_buf, ascii_set[wn_sorts[sort].top[i % 2]], xvga_ascii_xsize * i,
                   y1 * xvga_ascii_ysize, xvga_ascii_xsize, xvga_ascii_ysize);
        draw_frame(screen_buf, ascii_set[wn_sorts[sort].bottom[i % 2]], xvga_ascii_xsize * i,
                   y2 * xvga_ascii_ysize, xvga_ascii_xsize, xvga_ascii_ysize);
    }
    for (j = y1 + 1; j <= y2 - 1; j++) {
        draw_frame(screen_buf, ascii_set[wn_sorts[sort].left[i % 2]], x1 * xvga_ascii_xsize,
                   xvga_ascii_ysize * j, xvga_ascii_xsize, xvga_ascii_ysize);
        draw_frame(screen_buf, ascii_set[wn_sorts[sort].right[i % 2]], x2 * xvga_ascii_xsize,
                   xvga_ascii_ysize * j, xvga_ascii_xsize, xvga_ascii_ysize);
    }
    draw_frame(screen_buf, ascii_set[wn_sorts[sort].corner[0]], x1 * xvga_ascii_xsize,
               xvga_ascii_ysize * y1, xvga_ascii_xsize, xvga_ascii_ysize);
    draw_frame(screen_buf, ascii_set[wn_sorts[sort].corner[1]], xvga_ascii_xsize * x2,
               xvga_ascii_ysize * y1, xvga_ascii_xsize, xvga_ascii_ysize);
    draw_frame(screen_buf, ascii_set[wn_sorts[sort].corner[2]], x1 * xvga_ascii_xsize,
               xvga_ascii_ysize * y2, xvga_ascii_xsize, xvga_ascii_ysize);
    draw_frame(screen_buf, ascii_set[wn_sorts[sort].corner[3]], xvga_ascii_xsize * x2,
               xvga_ascii_ysize * y2, xvga_ascii_xsize, xvga_ascii_ysize);
    for (j = y1 + 1; j <= y2 - 1; j++)
        for (i = x1 + 1; i <= x2 - 1; i++)
            draw_frame(screen_buf, ascii_set[wn_sorts[sort].fill[(j * 2 % 5 + i * 7 % 4) % 3]],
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
