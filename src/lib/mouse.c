/* src/lib/mouse.c - WINLIB mouse.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\mouse.c).
   The seven winlib rows of RRR.EXE's 0x2935f-0x29c82 (reverse-engineering/analysis/rrr_libmap.tsv),
   in address order: rev_blt_char_ 0x2935f, xvga_check_mouse_buttons_ 0x29388, g_bk_mouse_get_
   0x294a6, g_bk_mouse_set_ 0x2952b, SET_MOUSE_ON 0x29854, SET_MOUSE_OFF 0x29881, handle_mouse_
   0x29bb9.
   2026-12-05: the rest of the module is Kleurboek's RKLEUR.EXE mouse.c, function for function in
   the same order and (where rrr_libmap.tsv could compare them, 24 bytes and up) byte for byte
   (research/discoveries.md "Sibling Davilex titles"). RKLEUR's debug info names the gaps too:
   set_mouse_anim_status_/get_mouse_anim_status_/set_mouse_hotspot_ (the 24 bytes at 0x2948e),
   TMP_SET_MOUSE_OFF/TMP_SET_MOUSE_ON (0x29824, 0x2983c), SET_MOUSE_ANIM_CTRL, SET_MOUSE_PRESS_1_ANIM,
   SET_MOUSE_DELAY, SET_MOUSE_PRESS_2_ANIM (0x299bc-0x29a02), check_mouse_installed_ 0x29a02 and
   EXIT_MOUSE_SYSTEM 0x29b84 (a lone `ret`). All of them are below, so the module is complete; only
   handle_mouse_ is REKEN's version rather than RKLEUR's.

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
extern void blt_char(void *dst, void *img, int x, int y, int w, int h);  /* 0x2425d, rcascii.c */
extern int  get_clipping_toggle(void);                        /* 0x23ff9, rcascii.c */
extern void debugmsg(const char *fmt, ...);                   /* 0x1f063, rctools.c */
extern int __cdecl fg_mousepos(int *x, int *y, int *buttons); /* 0x33d82, MOUSEPOS.ASM */
extern int __cdecl fg_mouseini(void);                         /* 0x33e09, MOUSEINI.ASM */
extern void __cdecl fg_mouselim(int minx, int maxx, int miny, int maxy);  /* 0x34c01, MOUSELIM.ASM */
extern void __cdecl fg_mousemov(int x, int y);                /* 0x34c8f, MOUSEMOV.ASM */
extern short handle_buttons(short y, short x);                /* 0x2e614, src/lib/rcbutton.c */
void g_bk_mouse_get(int x, int y);
void g_bk_mouse_set(short x, short y);
void g_fg_mouse_set(short x, short y);
void set_bk_mouse(void);
void get_bk_mouse(void);
extern int __cdecl fg_mousebut(int n, int *count, int *x, int *y); /* 0x33cdd, MOUSEBUT.ASM */

typedef struct {
    int   a00;
    short x;          /* +0x04 */
    short y;          /* +0x06 */
    short f08, f0a;   /* +0x08 INIT_MOUSE_SYSTEM clears both */
    short on;         /* +0x0c */
    short shown;      /* +0x0e */
    short ctrl;       /* +0x10 SET_MOUSE_ANIM_CTRL */
    short delay;      /* +0x12 SET_MOUSE_DELAY */
    short mode;       /* +0x14 which of the three animations g_fg_mouse_set shows */
    short f16;
    short anim, frame;    /* +0x18 SET_MOUSE_ANIM */
    short anim1, frame1;  /* +0x1c SET_MOUSE_PRESS_1_ANIM */
    short anim2, frame2;  /* +0x20 SET_MOUSE_PRESS_2_ANIM */
} rcs_mouse_s;        /* 0x24 bytes: mouse_bk_buffer follows at 0x80cf4 */

typedef struct { short f0; short image; } animstep;            /* rcobj.c's */
typedef struct { short count; short f2; animstep *steps; } animset;
typedef struct { void *img; short w, h; short f8, fa; } memimage;   /* rcimgret.c's */
extern animset  *xvga_anims;          /* 0x804bc, rcobj.c */
extern short     max_anim_ptr;        /* 0x600ca, rcobj.c */
extern memimage *xvga_mem_images;     /* 0x600d0, rcimgret.c */
extern short     max_mem_image_ptr;   /* 0x600d4, rcimgret.c */

extern short screen_w, screen_h;            /* 0x7f95e, 0x7f962 */
extern char *screen_buf;                    /* 0x7f954 */
extern int   keystate[];                    /* 0x804c0 */
extern short mouse_anim_set;                /* 0x6040c */
extern int   xvga_mx, xvga_my;              /* 0x6040e, 0x60412 */
extern short xvga_old_mouse;                /* 0x60416 */
extern int   hotspotx, hotspoty;            /* 0x60418, 0x6041c */
extern int   mouse_anim_allowedp;           /* 0x60420 */
extern int   button1, button2;              /* 0x60424, 0x60428 */
extern int   mouse_alloc_buffer_size;       /* 0x6042c */
extern short ms_set;                        /* 0x60430 */
extern int   init_mouse_ok;                 /* 0x60432 */
extern rcs_mouse_s rcs_mouse;               /* 0x80cd0 */
extern char *mouse_bk_buffer;               /* 0x80cf4 */
extern int   mouse_on;                      /* 0x80cf8 */
extern short old_ms_image_ysize;            /* 0x80cfc */
extern short ms_image_xsize;                /* 0x80cfe */
extern short ms_image_ysize;                /* 0x80d00 */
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

/* 0x293d6. The mouse position, kept so the whole cursor stays on the screen unless clipping is on. */
void xvga_get_mouse_pos(int *x, int *y)
{
    int buttons;

    fg_mousepos(x, y, &buttons);
    if (!get_clipping_toggle()) {
        if (*x + ms_image_xsize > screen_w)
            *x = screen_w - ms_image_xsize;
        if (*y + ms_image_ysize > screen_h)
            *y = screen_h - ms_image_ysize;
    }
}

/* 0x29437. Line 121 is the game's. */
void set_mouse_anim_frame(int frame)
{
    if (frame < 0 || frame >= xvga_anims[rcs_mouse.anim].count)
        rc_error(" %s(%d) : illegal frame nr for mouse %d (max %d), current animation %d\n", "mouse.c", 121,
                 frame, xvga_anims[rcs_mouse.anim].count, rcs_mouse.anim);
    rcs_mouse.frame = frame;
}

/* 0x2948e, 0x29494, 0x2949a. */
void set_mouse_anim_status(int on)
{
    mouse_anim_allowedp = on;
}

int get_mouse_anim_status(void)
{
    return mouse_anim_allowedp;
}

void set_mouse_hotspot(int x, int y)
{
    hotspotx = x;
    hotspoty = y;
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
        blt_char(screen_buf, mouse_bk_buffer, x, y, old_ms_image_xsize, old_ms_image_ysize);
    }
}

/* 0x295bb. Draw the cursor at (x, y): the current frame of the animation the mode picks (normal,
   button 1, button 2), stepped when animation is allowed, kept on the screen unless clipping is on,
   with the background saved first. */
void g_fg_mouse_set(short x, short y)
{
    int image;

    if (!mouse_anim_set)
        return;
    image = xvga_anims[rcs_mouse.anim].steps[rcs_mouse.frame].image;
    switch (rcs_mouse.mode) {
    case 0:
        if (mouse_anim_allowedp)
            rcs_mouse.frame = (rcs_mouse.frame + 1) % xvga_anims[rcs_mouse.anim].count;
        break;
    case 1:
        image = xvga_anims[rcs_mouse.anim1].steps[rcs_mouse.frame1].image;
        if (mouse_anim_allowedp)
            rcs_mouse.frame1 = (rcs_mouse.frame1 + 1) % xvga_anims[rcs_mouse.anim1].count;
        break;
    case 2:
        image = xvga_anims[rcs_mouse.anim2].steps[rcs_mouse.frame2].image;
        if (mouse_anim_allowedp)
            rcs_mouse.frame2 = (rcs_mouse.frame2 + 1) % xvga_anims[rcs_mouse.anim2].count;
        break;
    }
    ms_image_xsize = xvga_mem_images[image].w;
    ms_image_ysize = xvga_mem_images[image].h;
    if (!get_clipping_toggle()) {
        if (x > screen_w - ms_image_xsize)
            x = screen_w - ms_image_xsize;
        if (x < 0)
            x = 0;
        if (y > screen_h - ms_image_ysize)
            y = screen_h - ms_image_ysize;
        if (y < 0)
            y = 0;
    }
    old_ms_image_xsize = xvga_mem_images[image].w;
    old_ms_image_ysize = xvga_mem_images[image].h;
    g_bk_mouse_get(x, y);
    blt_char(screen_buf, xvga_mem_images[image].img, x, y, ms_image_xsize, ms_image_ysize);
}

/* 0x29790. Restore the background under the drawn cursor; ms_set counts the hides. */
void set_bk_mouse(void)
{
    if (mouse_anim_set && rcs_mouse.shown) {
        g_bk_mouse_set(rcs_mouse.x, rcs_mouse.y);
        ms_set++;
    }
}

/* 0x297c1. Save the background at the mouse and, once every hide is matched, draw the cursor. */
void get_bk_mouse(void)
{
    if (mouse_anim_set && rcs_mouse.shown) {
        rcs_mouse.x = xvga_mx;
        rcs_mouse.y = xvga_my;
        g_bk_mouse_get(xvga_mx, xvga_my);
        ms_set--;
        if (ms_set <= 0)
            g_fg_mouse_set(xvga_mx, xvga_my);
    }
}

/* 0x29824, 0x2983c. */
void _pascal TMP_SET_MOUSE_OFF(void)
{
    if (mouse_anim_set && mouse_on)
        set_bk_mouse();
}

void _pascal TMP_SET_MOUSE_ON(void)
{
    if (mouse_anim_set && mouse_on)
        get_bk_mouse();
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

/* 0x298ae. Lines 369, 376, 379 are the game's. */
void _pascal SET_MOUSE_ANIM(short anim)
{
    short image;

    if (anim < 0 || anim >= max_anim_ptr)
        rc_error(" %s(%d) : illegal animation for mouse %d (max %d), current animation %d\n", "mouse.c", 369,
                 anim, max_anim_ptr);
    rcs_mouse.anim = anim;
    rcs_mouse.frame = 0;
    image = xvga_anims[anim].steps[0].image;
    if (image < 0 || image >= max_mem_image_ptr)
        rc_error("%s(%d) : image %d used, is out side bounds (%d).\n", "mouse.c", 376, image, max_mem_image_ptr);
    if (xvga_mem_images[image].img == 0)
        rc_error("%s(%d) : mouse image (%d) is trying to dereference a NULL pointer.\n", "mouse.c", 379, image);
    if (!mouse_anim_set) {
        ms_image_xsize = xvga_mem_images[image].w;
        ms_image_ysize = xvga_mem_images[image].h;
        old_ms_image_xsize = xvga_mem_images[image].w;
        old_ms_image_ysize = xvga_mem_images[image].h;
        mouse_anim_set = 1;
        g_bk_mouse_get(xvga_mx, xvga_my);
    }
}

/* 0x299bc-0x29a02. */
void _pascal SET_MOUSE_ANIM_CTRL(short v)
{
    rcs_mouse.ctrl = v;
}

void _pascal SET_MOUSE_PRESS_1_ANIM(short anim)
{
    rcs_mouse.frame1 = 0;
    rcs_mouse.anim1 = anim;
}

void _pascal SET_MOUSE_DELAY(short d)
{
    rcs_mouse.delay = d;
}

void _pascal SET_MOUSE_PRESS_2_ANIM(short anim)
{
    rcs_mouse.frame2 = 0;
    rcs_mouse.anim2 = anim;
}

/* 0x29a02. */
int check_mouse_installed(void)
{
    return init_mouse_ok;
}

/* 0x29a08. Lines 432-462 are the game's; a missing driver is only logged. */
void _pascal INIT_MOUSE_SYSTEM(void)
{
    if (fg_mouseini() < 0) {
        debugmsg(" %s(%d) : mouse driver NOT found\n", "mouse.c", 432);
        return;
    }
    debugmsg(" %s(%d) : mouse driver installed\n", "mouse.c", 436);
    rcs_mouse.shown = 1;
    rcs_mouse.on = 1;
    xvga_old_mouse = 1;
    rcs_mouse.f08 = 0;
    rcs_mouse.f0a = 0;
    rcs_mouse.mode = 0;
    fg_mouselim(0, screen_w - 1, 0, screen_h - 1);
    fg_mousemov(screen_w / 2, screen_h / 2);
    xvga_get_mouse_pos(&xvga_mx, &xvga_my);
    if (!init_mouse_ok) {
        if ((mouse_bk_buffer = malloc(mouse_alloc_buffer_size)) == NULL)
            rc_error(" %s(%d) : mouse buffer allocation failed.", "mouse.c", 453);
    }
    rcs_mouse.x = xvga_mx;
    rcs_mouse.y = xvga_my;
    init_mouse_ok = 1;
    mouse_on = rcs_mouse.on;
    debugmsg(" %s(%d) : mouse driver init ok\n", "mouse.c", 462);
}

/* 0x29b42. Line 473 is the game's. */
void set_mouse_alloc_buffer_size(int n)
{
    mouse_alloc_buffer_size = n;
    if (init_mouse_ok) {
        free(mouse_bk_buffer);
        if ((mouse_bk_buffer = malloc(mouse_alloc_buffer_size)) == NULL)
            rc_error(" %s(%d) : mouse buffer allocation failed.", "mouse.c", 473);
    }
}

/* 0x29b84. */
void _pascal EXIT_MOUSE_SYSTEM(void)
{
}

/* 0x29b85. Its tail is get_bk_mouse's (0x29bb4 `jmp 0x29816`). */
void update_mouse_cursor(void)
{
    g_bk_mouse_set(rcs_mouse.x, rcs_mouse.y);
    rcs_mouse.x = xvga_mx;
    rcs_mouse.y = xvga_my;
    g_fg_mouse_set(xvga_mx, xvga_my);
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
