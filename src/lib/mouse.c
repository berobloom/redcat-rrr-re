/* src/lib/mouse.c - WINLIB mouse.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\mouse.c).
   The seven winlib rows of RRR.EXE's 0x2935f-0x29c82 (reverse-engineering/analysis/rrr_libmap.tsv),
   in address order: rev_blt_char_ 0x2935f, xvga_check_mouse_buttons_ 0x29388, g_bk_mouse_get_
   0x294a6, g_bk_mouse_set_ 0x2952b, SET_MOUSE_ON 0x29854, SET_MOUSE_OFF 0x29881, handle_mouse_
   0x29bb9.
   NOT IN THIS FILE: the rows the TSV leaves unknown, 0x293d6-0x294a6 (xvga_get_mouse_pos_ by its
   place in handle_mouse_, see below), 0x295bb-0x29854 (665 bytes: RRR's set_bk_mouse_ 0x29790 and
   get_bk_mouse_ 0x297c1 and what is before them), 0x298ae-0x29a08 and 0x29b84-0x29bb9
   (update_mouse_cursor_ 0x29b85), and the davilex-diff row 0x29a08-0x29b84. Those functions are
   RRR's own variants of REKEN's (other fixup targets or other code), out of scope per QUEUE Q7.

   The module's data globals are declared extern here and named in rrr_names.txt, not defined:
   RRR's layout of them is not REKEN's (below), so a definition here could not sit where the game's
   does until the variant functions are written too.

   CONFIRMED: the names of the globals, from REKEN's identical code. REKEN's handle_mouse_ 0x1fd91
   has the same bytes as RRR's 0x29bb9 apart from fixups, and each of its fixups lands on a REKEN
   global wdbg.py names, so the RRR address in the same slot is that global:
     0x6040c  _mouse_anim_set   (REKEN 0x46f3c; the gate every function here tests)
     0x6040e  _xvga_mx          (REKEN 0x66c80)    0x60412  _xvga_my  (REKEN 0x66c7c)
     0x60418  _hotspotx         (REKEN 0x46f40)    0x6041c  _hotspoty (REKEN 0x46f44)
     0x60432  _init_mouse_ok    (REKEN 0x46f56, the "can't handle uninitialised mouse" test)
     0x80cd0  _rcs_mouse        (REKEN 0x66c58; +4/+6 the drawn cursor's x/y, +0xc on)
   and from the other functions: 0x60416 _xvga_old_mouse (SET_MOUSE_ON, REKEN 0x46f3e), 0x60424/
   0x60428 _button1/_button2 (xvga_check_mouse_buttons_, REKEN 0x46f4c/0x46f50), 0x80cf4
   _mouse_bk_buffer (REKEN 0x66c54), 0x80cf8 _mouse_on (REKEN 0x66c84), 0x80cfc/0x80cfe/0x80d00/
   0x80d02 _old_ms_image_ysize/_ms_image_xsize/_ms_image_ysize/_old_ms_image_xsize (REKEN 0x66c88-
   0x66c8e, same order). RRR keeps _xvga_mx/_xvga_my in _DATA right after _mouse_anim_set, where
   REKEN has them in _BSS, and has 4 more bytes before _init_mouse_ok: a different version of the
   module. The game's _DATA holds hotspotx = hotspoty = 10 (0x60418, 0x6041c).
   CONFIRMED: _xvga_mx is the column. handle_mouse_ passes &_xvga_mx as the first argument of
   xvga_get_mouse_pos_ (0x29bf5), which hands it to Fastgraph MOUSEPOS.ASM 0x33d82 as its first
   pointer, and MOUSEPOS stores INT 33h function 3's CX - the column - through that pointer
   (0x33d91-0x33dee); xvga_get_mouse_pos_ clamps it against screen_w (0x29405). So handle_mouse_
   calls handle_buttons_ with (x + hotspotx, y + hotspoty), while handle_buttons_ compares its first
   parameter with the record fields SET_BUTTON draws as rows (src/lib/rcbutton.c): one of the two
   transposes. Whether a click on a button in the game misses is not tested (open-questions.md). */

#include <stdlib.h>

extern void rc_error(char *fmt, ...);                         /* 0x1be78, rctools.c */
extern void draw_frame(void *dst, void *img, int x, int y, int w, int h);  /* 0x2425d */
extern short handle_buttons(short y, short x);                /* 0x2e614, src/lib/rcbutton.c */
extern void xvga_get_mouse_pos(int *x, int *y);               /* 0x293d6, RRR's variant */
extern void update_mouse_cursor(void);                        /* 0x29b85, RRR's variant */
extern void set_bk_mouse(void);                               /* 0x29790, RRR's variant */
extern void get_bk_mouse(void);                               /* 0x297c1, RRR's variant */
extern int __cdecl fg_mousebut(int n, int *count, int *x, int *y); /* 0x33cdd, MOUSEBUT.ASM */

typedef struct {
    int   a00;
    short x;          /* +0x04 */
    short y;          /* +0x06 */
    int   a08;
    short on;         /* +0x0c */
    short shown;      /* +0x0e */
} rcs_mouse_s;

extern short screen_w, screen_h;            /* 0x7f95e, 0x7f962 */
extern char *screen_buf;                    /* 0x7f954 */
extern int   keystate[];                    /* 0x804c0 */
extern short mouse_anim_set;                /* 0x6040c */
extern int   xvga_mx, xvga_my;              /* 0x6040e, 0x60412 */
extern short xvga_old_mouse;                /* 0x60416 */
extern int   hotspotx, hotspoty;            /* 0x60418, 0x6041c */
extern int   button1, button2;              /* 0x60424, 0x60428 */
extern int   init_mouse_ok;                 /* 0x60432 */
extern rcs_mouse_s rcs_mouse;               /* 0x80cd0 */
extern char *mouse_bk_buffer;               /* 0x80cf4 */
extern int   mouse_on;                      /* 0x80cf8 */
extern short old_ms_image_ysize;            /* 0x80cfc */
extern short old_ms_image_xsize;            /* 0x80d02 */

/* 0x2935f. A w x h block from src to a packed dst; gap is what src skips after each row. */
void rev_blt_char(char *src, char *dst, int w, int h, int gap)
{
    int y, x;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++)
            *dst++ = *src++;
        src += gap;
    }
}

/* 0x29388. Bit 0: left button, bit 1: right button. */
void xvga_check_mouse_buttons(int *buttons, int *x, int *y)
{
    fg_mousebut(1, &button1, x, y);
    fg_mousebut(2, &button2, x, y);
    *buttons = 0;
    if (button1)
        *buttons = 1;
    if (button2)
        *buttons += 2;
}

/* 0x294a6. Saves the screen under the cursor into mouse_bk_buffer. */
void g_bk_mouse_get(int x, int y)
{
    if (mouse_anim_set) {
        if (x > screen_w - old_ms_image_xsize)
            x = screen_w - old_ms_image_xsize;
        if (x < 0)
            x = 0;
        if (y > screen_h - old_ms_image_ysize)
            y = screen_h - old_ms_image_ysize;
        if (y < 0)
            y = 0;
        rev_blt_char(screen_buf + y * screen_w + x, mouse_bk_buffer, old_ms_image_xsize,
                     old_ms_image_ysize, screen_w - old_ms_image_xsize);
    }
}

/* 0x2952b. Puts the saved background back. */
void g_bk_mouse_set(short x, short y)
{
    if (mouse_anim_set) {
        if (x > screen_w - old_ms_image_xsize)
            x = screen_w - old_ms_image_xsize;
        if (x < 0)
            x = 0;
        if (y > screen_h - old_ms_image_ysize)
            y = screen_h - old_ms_image_ysize;
        if (y < 0)
            y = 0;
        draw_frame(screen_buf, mouse_bk_buffer, x, y, old_ms_image_xsize, old_ms_image_ysize);
    }
}

/* 0x29854 */
void _pascal SET_MOUSE_ON(void)
{
    if (mouse_anim_set) {
        rcs_mouse.on = xvga_old_mouse;
        if (rcs_mouse.on)
            get_bk_mouse();
        mouse_on = rcs_mouse.on;
    }
}

/* 0x29881 */
void _pascal SET_MOUSE_OFF(void)
{
    if (mouse_anim_set) {
        if (rcs_mouse.on)
            set_bk_mouse();
        rcs_mouse.on = 0;
        mouse_on = 0;
    }
}

/* 0x29bb9. One poll: moves the cursor, and a left click goes to the buttons, a right click
   presses key 1 (Esc). CONFIRMED (MATCH): the game tests handle_buttons' result with `test ax,ax;
   jne E; jge E; jmp E` (0x29c5a-0x29c61), three branches to one epilogue. Only a source with two
   redundant tests gives it: `k != 0` (or `k`) then `k < 0`; `k > 0` first gives `jg` (1 row), a plain
   `return handle_buttons(...)` 8 rows (.work/pi/mouse/v.py, v2.py). What the source meant by them
   is not known. */
short handle_mouse(void)
{
    int x, y, buttons;
    short k;

    if (rcs_mouse.on && mouse_anim_set) {
        if (!init_mouse_ok)
            rc_error("can't handle uninitialised mouse");
        xvga_get_mouse_pos(&xvga_mx, &xvga_my);
        if (rcs_mouse.x != xvga_mx || rcs_mouse.y != xvga_my)
            update_mouse_cursor();
        xvga_check_mouse_buttons(&buttons, &x, &y);
        if (buttons & 1) {
            k = handle_buttons(xvga_mx + hotspotx, xvga_my + hotspoty);
            if (k != 0) return k;
            if (k < 0) return k;
            return k;
        }
        if (buttons & 2) {
            keystate[1] = 1;
            return 1;
        }
    }
    return 0;
}
