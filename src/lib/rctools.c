/* src/lib/rctools.c - WINLIB rctools.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\
   rctools.c): screen buffer, virtual buffers, compiled tiles, word-wrapped text and the message
   boxes. The 25 winlib rows of RRR.EXE's 0x1f063-0x20b80 (reverse-engineering/analysis/
   rrr_libmap.tsv), in address order: debugmsg_ 0x1f063, ALT_X_PRESSED 0x1f0d5, xvga_clear_screen_
   0x1f329, free_xvga_screen_buffer_ 0x1f46d, check_screen_ 0x1f4f7, init_screen_buffer_ 0x1f515,
   disable_vb_ 0x1f579, enable_vb_ 0x1f5a0, EXIT_XVGA_LIB 0x1f64a, SET_TEXT_MODE 0x1f675,
   alloc_xvga_sprites_ 0x1f83f, set_mem_layers_ 0x1fa08, compile_sprite_ 0x1fa1b, draw_bk_image_
   0x1fa94, draw_bk_image_ptr_ 0x1fabb, buffer_printf_ 0x201c0, calc_word_length_ 0x2031e,
   calc_space_length_ 0x20342, calc_line_length_ 0x20364, calc_nr_of_lines_ 0x203d2,
   print_centered_wrapped_ 0x20446, print_wrapped_ 0x20548, SET_MSG_COLORS 0x205fa, message_
   0x20651, yn_message_ 0x208b1.
   NOT IN THIS FILE: the davilex-diff rows 0x1f222-0x1f329, 0x1f367-0x1f46d (xvga_restore_screen_,
   xvga_store_screen_, ...), 0x1f604-0x1f64a (xvga_do_screen_update_), 0x1f680-0x1f83f,
   0x1f8e6-0x1fa08 and 0x1fad6-0x201c0 (load_xvga_map_images_, scr_printf_, ...), and the gaps the
   TSV leaves unknown. RRR's own variants, out of scope per QUEUE Q7.
   src/ calls three of these by older names: debug_printf (debugmsg_), tile_to_xvga
   (compile_sprite_) and draw_tile (draw_bk_image_); rrr_names.txt carries both.

   CONFIRMED: every global and callee name, from REKEN's copies of these 25 functions (same bytes
   apart from fixups; reverse-engineering/tools/slotmap.py). The globals are extern: RRR's rctools
   _DATA has 4 more bytes than REKEN's after _xvga_bs_ok, so a definition here could not sit where
   the game's does. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

extern void rc_error(char *fmt, ...);                         /* 0x1be78, REKEN fatal_exit_ */
extern int  save_pcx_file(char *name);                        /* 0x23c7a, rcpcx.c */
extern short get_ascii_fg_color(void);                        /* 0x23efe, rcascii.c */
extern short get_ascii_bk_color(void);                        /* 0x23f05, rcascii.c */
extern void __pascal SET_ASCII_FG_COLOR(short c);             /* 0x24879, rcascii.c */
extern void __pascal SET_ASCII_BK_COLOR(short c);             /* 0x24942, rcascii.c */
extern int  write_buffer_text_xysize(char *buf, int x, int y, int w, int h, char *text); /* 0x24fe3 */
extern void __pascal G_WRITE_WORD(char *s);                   /* 0x250b6, rcascii.c */
extern void __pascal G_SET_TEXTPOSITION(short x, short y);    /* 0x2539b, rcascii.c */
extern void __pascal WN_UNSET(void *w);                       /* 0x2593d, rcascii.c */
extern void __pascal WN_SET(void *w, short x, short y);       /* 0x25966, rcascii.c */
extern void __pascal EMPTY_KEY_BUFFER(void);                  /* 0x2698a, int9v2.c */
extern void __pascal UNINSTALLINT9(void);                     /* 0x26a73, int9v2.c */
extern int  __pascal KEYISPRESSED(short key);                 /* 0x26a9e, int9v2.c */
extern void __pascal EXIT_MOUSE_SYSTEM(void);                 /* 0x29b84, mouse.c */
extern short handle_mouse(void);                              /* 0x29bb9, mouse.c */
extern void set_bk_mouse(void);                               /* 0x29790, mouse.c */
extern void get_bk_mouse(void);                               /* 0x297c1, mouse.c */
extern void activate_xvga_buttons(void *b);                   /* 0x2e369, rcbutton.c */
extern int  show_active_buttons(void);                        /* 0x2e555, rcbutton.c */
extern void __pascal DEALLOC_XVGA_SPRITES(void);              /* 0x1f80c */
extern int __cdecl fg_setmode(int mode);                      /* 0x28ac1, SETMODE.ASM */
extern int __cdecl fg_vbclose(void);                          /* 0x2e688, Fastgraph */
extern int __cdecl fg_vbdefine(char *buf, int w, int h);      /* 0x2e70e, Fastgraph */
extern int __cdecl fg_vbopen(int handle);                     /* 0x2e785, Fastgraph */
int message(char *fmt, ...);

/* The compiled tile routines compile_sprite_ writes: `mov dword [edi+off], imm32` runs and a ret,
   so they take the destination in EDI. CONFIRMED (draw_bk_image_ and draw_bk_image_ptr_ MATCH on
   it): the source loads EDI with a one-instruction inline pragma and then calls the routine with no
   arguments - the game builds the address in EAX and does `mov edi,eax` (0x1faae, 0x1fac8). A
   function-pointer type with `parm [edi]` builds it in EDI directly: 12 and 10 rows, whatever its
   modify list (.work/pi/rctools/v5.py, v6.py). */
typedef void tile_fn(void);
void set_edi(char *p);
#pragma aux set_edi = "mov edi, eax" parm [eax] modify [edi];

typedef struct {
    tile_fn *fn;      /* +0 */
    char     pad[6];
} mem_bk_rec;         /* 10 bytes (draw_bk_image_ 0x1fa98 `imul ecx,ecx,0xa`) */

typedef struct {
    short a0, a2, a4, a6;
    short f08;
    short a0a, a0c, a0e;
} xvga_sprite;        /* 16 bytes */

/* A button record as rcbutton.c reads it (0x16 bytes); see message_ for the field roles. */
typedef struct {
    int   id;
    short type, key, anim;
    short f0a, f0c, f0e, f10;
    void *bits;
} button_rec;

typedef struct {
    short x, y, h, w, sort;
    int   f0a;
} msg_wn_t;           /* 14 bytes: REKEN's _msg_wn 2:0x06f1b .. _msg_clr_set 2:0x06f29 */

extern short screen_w, screen_h;            /* 0x7f95e, 0x7f962 (REKEN _scr_x_size, _scr_y_size) */
extern char *screen_buf;                    /* 0x7f954 (REKEN _xvga_screen) */
extern int   mouse_on;                      /* 0x80cf8 */
extern int   xvga_ascii_ysize, xvga_ascii_xsize;    /* 0x804a4, 0x804b0 */
extern short current_ascii_set_set;         /* 0x6007a */
extern short xvga_wrap_on;                  /* 0x5feb8 */
extern char  xvga_sprites_alloc;            /* 0x5febc */
extern xvga_sprite *xvga_sprites;           /* 0x5fec0 (src/'s sprites) */
extern button_rec ok[1];                    /* 0x5fecc */
extern button_rec jn[2];                    /* 0x5fef8 */
extern int   debug_file_ok;                 /* 0x5ff3c (src/'s debug_on) */
extern short xvga_bs_ok;                    /* 0x5ff40 */
extern int   screen_alloc_ok;               /* 0x5ff4e */
extern int   vb_enabled;                    /* 0x5ff52 */
extern short mem_layers;                    /* 0x5ff59 */
extern msg_wn_t msg_wn;                     /* 0x5ff5b */
extern int   msg_clr_set;                   /* 0x5ff69 */
extern int   msg_bk_clr, msg_fg_clr;        /* 0x7f8f0, 0x7f8f4 */
extern int   check_char_pos;                /* 0x7f8f8 */
extern int   xvga_handle;                   /* 0x7f8fc */
extern char *xvga_buffer_screen;            /* 0x7f94c */
extern mem_bk_rec *mem_bk_ptr;              /* 0x7f950 */
extern short words;                         /* 0x7f958 */
extern short foto_nr;                       /* 0x7f95a */
extern short max_sprite_ptr;                /* 0x7f964 (src/'s num_sprites) */

/* 0x1f063. Appends a formatted line to debug.txt while /DEBUG is on. */
void debugmsg(char *fmt, ...)
{
    FILE *fp;
    char buf[200];
    va_list args;

    if (debug_file_ok && (fp = fopen("debug.txt", "at+")) != NULL) {
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        fprintf(fp, buf);
        fclose(fp);
    }
}

/* 0x1f0d5. Alt held: Ctrl-Alt-X quits, Alt-F8 saves a make_screenshot fotoN.pcx. */
void __pascal ALT_X_PRESSED(void)
{
    char name[80];

    if (KEYISPRESSED(0x38)) {
        if (KEYISPRESSED(0x1d) && KEYISPRESSED(0x2d))
            rc_error("CTRL-ALT-X pressed");
        if (KEYISPRESSED(0x42)) {
            sprintf(name, "foto%d.pcx", foto_nr++ + 1);
            save_pcx_file(name);
            message("file %s is aangemaakt.", name);
        }
    }
}

/* 0x1f329 */
void xvga_clear_screen(int colour)
{
    if (mouse_on)
        set_bk_mouse();
    memset(screen_buf, colour, screen_w * screen_h);
    if (mouse_on)
        get_bk_mouse();
}

/* 0x1f46d */
void free_xvga_screen_buffer(void)
{
    if (screen_alloc_ok) {
        screen_alloc_ok = 0;
        free(screen_buf);
    }
}

/* 0x1f4f7. The '?' init_screen_buffer_ put after the screen: a write past the end kills it. */
void check_screen(void)
{
    if (screen_buf[check_char_pos] != '?')
        rc_error("check char  != '?'");
}

/* 0x1f515 */
int init_screen_buffer(int w, int h)
{
    if (screen_alloc_ok)
        free_xvga_screen_buffer();
    screen_buf = malloc(w * h + 10);
    if (screen_buf == NULL)
        rc_error("startup memory allocation : not enough memory free\n");
    screen_w = w;
    screen_h = h;
    check_char_pos = w * h;
    screen_buf[check_char_pos] = '?';
    screen_alloc_ok = 1;
    return 0;
}

/* 0x1f579 */
int disable_vb(void)
{
    if (vb_enabled) {
        fg_vbclose();
        vb_enabled = 0;
        return 0;
    }
    return 1000;
}

/* 0x1f5a0. Makes the screen buffer Fastgraph's active virtual buffer. */
int enable_vb(void)
{
    if (!screen_alloc_ok)
        rc_error("to enable virtual buffers you need to allocate screen buffers");
    if (!vb_enabled) {
        xvga_handle = fg_vbdefine(screen_buf, screen_w, screen_h);
        fg_vbopen(xvga_handle);
        vb_enabled = 1;
        return 0;
    }
    return 1000;
}

/* 0x1f64a */
void __pascal EXIT_XVGA_LIB(int unused)
{
    disable_vb();
    EXIT_MOUSE_SYSTEM();
    UNINSTALLINT9();
    free_xvga_screen_buffer();
    if (xvga_bs_ok)
        free(xvga_buffer_screen);
}

/* 0x1f675 */
void __pascal SET_TEXT_MODE(void)
{
    fg_setmode(3);
}

/* 0x1f83f. n empty sprite slots; 2000 if there is no memory. */
int alloc_xvga_sprites(short n)
{
    short i;

    if (xvga_sprites_alloc)
        DEALLOC_XVGA_SPRITES();
    max_sprite_ptr = n;
    xvga_sprites = malloc(n * 16);
    if (xvga_sprites == NULL)
        return 2000;
    for (i = 0; i < max_sprite_ptr; i++) {
        xvga_sprites[i].a0 = 0;
        xvga_sprites[i].a2 = 0;
        xvga_sprites[i].a0e = 0;
        xvga_sprites[i].f08 = 1;
        xvga_sprites[i].a0a = 0;
        xvga_sprites[i].a0c = 0;
    }
    xvga_sprites_alloc = 1;
    return 0;
}

/* 0x1fa08 */
void set_mem_layers(short n)
{
    if (n >= 0)
        mem_layers = n;
}

/* 0x1fa1b. Compiles a w x h tile at src into code at dst: one `mov dword [edi+off], imm32`
   (C7 87) per four pixels, off stepping through screen rows, and a final ret (C3). */
void compile_sprite(unsigned char *src, unsigned char *dst, int w, int h)
{
    int x, y, off, n;

    n = w / 4;
    off = 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < n; x++) {
            *dst++ = 0xc7;
            *dst++ = 0x87;
            *(int *)dst = off;
            dst += 4;
            *dst++ = src[0];
            *dst++ = src[1];
            *dst++ = src[2];
            *dst++ = src[3];
            src += 4;
            off += 4;
        }
        off += screen_w - w;
    }
    *dst = 0xc3;
}

/* 0x1fa94. Runs compiled tile n at (x, y) of the screen buffer. */
void draw_bk_image(int n, int x, int y)
{
    set_edi(screen_buf + x + y * screen_w);
    mem_bk_ptr[n].fn();
}

/* 0x1fabb. The same into another buffer of the given pitch. */
void draw_bk_image_ptr(char *buf, int n, int x, int y, int pitch)
{
    set_edi(buf + x + y * pitch);
    mem_bk_ptr[n].fn();
}

/* 0x201c0 */
int buffer_printf(char *buf, int w, int h, int x, int y, char *fmt, ...)
{
    char text[140];
    va_list args;

    va_start(args, fmt);
    vsprintf(text, fmt, args);
    va_end(args);
    if (xvga_ascii_ysize <= 0)
        rc_error("%s(%d) : ascii y size <?= 0 ???", "rctools.c", 1049);
    if (xvga_ascii_xsize <= 0)
        rc_error("%s(%d) : ascii x size <?= 0 ???", "rctools.c", 1054);
    if (y < 0 || y > h) {
        rc_error("%s(%d) : trying to print beyond screen limits %d", "rctools.c", 1060, y);
        return 1;
    }
    if (x < 0 || x > w) {
        rc_error("%s(%d) : trying to print beyond screen limits %d", "rctools.c", 1067, x);
        return 1;
    }
    if (w <= 0 || h <= 0) {
        rc_error("%s(%d) : trying to print in empty or negative sized buffer (%d,%d)\n", "rctools.c",
                 1073, w, h);
        return 1;
    }
    write_buffer_text_xysize(buf, x, y, w, h, text);
    return 0;
}

/* 0x2031e. Length of the word at s, the separator after it counted. */
short calc_word_length(char *s)
{
    short i;
    char c;

    i = 0;
    for (;;) {
        c = s[i++];
        switch (c) {
        case 0:
        case 9:
        case 10:
        case ' ':
            return i;
        }
    }
}

/* 0x20342. Length of the run of separators at s, the next character counted. */
short calc_space_length(char *s)
{
    short i;
    char c;

    i = 0;
    for (;;) {
        c = s[i++];
        switch (c) {
        case 0:
        case 9:
        case 10:
        case ' ':
            break;
        default:
            return i;
        }
    }
}

/* 0x20364. How much of text fits on one line from column indent to column width. */
short calc_line_length(short indent, short width, char *text)
{
    short len, i, l, w;

    i = 0;
    l = 0;
    len = strlen(text);
    words = 0;
    do {
        w = calc_word_length(text + i);
        if (indent + l + w > width)
            break;
        i += w;
        l += w;
        words++;
        i += calc_space_length(text + i) - 1;
    } while (i < len);
    return l;
}

/* 0x203d2 */
short calc_nr_of_lines(short indent, short width, char *text)
{
    short len, i, l, w, n;

    i = 0;
    l = 0;
    len = strlen(text);
    n = 1;
    do {
        w = calc_word_length(text + i);
        if (indent + l + w <= width) {
            i += w;
            l += w;
        } else {
            n++;
            l = 0;
        }
        i += calc_space_length(text + i) - 1;
    } while (i < len);
    return n;
}

/* 0x20446. Writes text centred between columns left and right from row y; returns the last row. */
short print_centered_wrapped(short left, short y, short right, char *text)
{
    short len, i, off, w;

    len = strlen(text);
    i = 0;
    if (mouse_on)
        set_bk_mouse();
    off = (right - left - calc_line_length(left, right, text + i)) / 2;
    do {
        w = calc_word_length(text + i);
        if (left + off + w <= right) {
            G_SET_TEXTPOSITION(left + off, y);
            G_WRITE_WORD(text + i);
            i += w - 1;
            off += w;
        } else {
            off = (right - left - calc_line_length(left, right, text + i)) / 2;
            y++;
        }
        i += calc_space_length(text + i) - 1;
    } while (i < len);
    if (mouse_on)
        get_bk_mouse();
    return y;
}

/* 0x20548. The same, left aligned. */
short print_wrapped(short left, short y, short right, char *text)
{
    short len, i, l, w;

    i = 0;
    l = 0;
    len = strlen(text);
    if (mouse_on)
        set_bk_mouse();
    do {
        w = calc_word_length(text + i);
        if (left + l + w <= right) {
            G_SET_TEXTPOSITION(left + l, y);
            G_WRITE_WORD(text + i);
            i += w;
            l += w;
        } else {
            l = 0;
            y++;
        }
        i += calc_space_length(text + i) - 1;
    } while (i < len);
    if (mouse_on)
        get_bk_mouse();
    return y;
}

/* 0x205fa */
void __pascal SET_MSG_COLORS(int fg, int bk)
{
    if (fg < 0 || fg >= 256)
        rc_error(" %s(%d) : trying to set fg colors beyond color scope :%d", fg);
    if (bk < 0 || bk >= 256)
        rc_error(" %s(%d) : trying to set bk colors beyond color scope :%d", bk);
    msg_fg_clr = fg;
    msg_bk_clr = bk;
}

/* 0x20651. A centred box with the text and an OK button, until Esc (0) or Enter/F7/O (1).
   Button fields +0x0a/+0x0e get the horizontal extent here (centred in screen_w) and
   +0x0c/+0x10 the vertical one. */
int message(char *fmt, ...)
{
    int fg, bk;
    char buf[200];
    va_list args;
    short t;

    fg = get_ascii_fg_color();
    bk = get_ascii_bk_color();
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    msg_wn.f0a = 0;
    if (strlen(buf) + 2 > 30)
        msg_wn.w = 32;
    else
        msg_wn.w = strlen(buf) + 4;
    msg_wn.h = calc_nr_of_lines(0, msg_wn.w - 2, buf) + 7;
    WN_SET(&msg_wn, -1, -1);
    if (msg_clr_set) {
        SET_ASCII_FG_COLOR(msg_fg_clr);
        SET_ASCII_BK_COLOR(msg_bk_clr);
    }
    if (xvga_wrap_on)
        print_centered_wrapped(msg_wn.x + 1, msg_wn.y + 1, msg_wn.x + msg_wn.w, buf);
    else
        print_wrapped(msg_wn.x + 1, msg_wn.y + 1, msg_wn.x + msg_wn.w, buf);
    activate_xvga_buttons(ok);
    t = msg_wn.y * (short)xvga_ascii_ysize + (msg_wn.h - 3) * (short)xvga_ascii_ysize;
    ok[0].f0c = t - 2;
    ok[0].f0a = (screen_w - 62) / 2;
    ok[0].f10 = t + 31;
    ok[0].f0e = ok[0].f0a + 62;
    show_active_buttons();
    EMPTY_KEY_BUFFER();
    for (;;) {
        handle_mouse();
        if (KEYISPRESSED(1)) {
            while (KEYISPRESSED(1))
                ;
            WN_UNSET(&msg_wn);
            if (msg_clr_set) {
                SET_ASCII_FG_COLOR(fg);
                SET_ASCII_BK_COLOR(bk);
            }
            return 0;
        }
        if (KEYISPRESSED(0x1c) || KEYISPRESSED(0x41) || KEYISPRESSED(0x18)) {
            while (KEYISPRESSED(0x1c) || KEYISPRESSED(0x41) || KEYISPRESSED(0x18))
                ;
            WN_UNSET(&msg_wn);
            if (msg_clr_set) {
                SET_ASCII_FG_COLOR(fg);
                SET_ASCII_BK_COLOR(bk);
            }
            return 1;
        }
    }
}

/* 0x208b1. The same with Ja/Nee buttons: Esc or N gives 0, Enter, F7, O or J gives 1. */
int yn_message(char *fmt, ...)
{
    int bk, fg;
    char buf[200];
    va_list args;
    short t;

    fg = get_ascii_fg_color();
    bk = get_ascii_bk_color();
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    msg_wn.f0a = 0;
    if (strlen(buf) + 2 > 30)
        msg_wn.w = 32;
    else
        msg_wn.w = strlen(buf) + 4;
    if (!current_ascii_set_set)
        rc_error("%s(%d) : you did not specify an ascii set to use", "rctools.c", 1365);
    msg_wn.h = calc_nr_of_lines(0, msg_wn.w - 3, buf) + 7;
    WN_SET(&msg_wn, -1, -1);
    if (msg_clr_set) {
        SET_ASCII_FG_COLOR(msg_fg_clr);
        SET_ASCII_BK_COLOR(msg_bk_clr);
    }
    if (xvga_wrap_on)
        print_centered_wrapped(msg_wn.x + 1, msg_wn.y + 1, msg_wn.x + msg_wn.w, buf);
    else
        print_wrapped(msg_wn.x + 1, msg_wn.y + 1, msg_wn.x + msg_wn.w, buf);
    activate_xvga_buttons(jn);
    t = msg_wn.y * (short)xvga_ascii_ysize + (msg_wn.h - 3) * (short)xvga_ascii_ysize;
    jn[0].f0c = t - 2;
    jn[0].f10 = t + 31;
    jn[1].f10 = t + 31;
    jn[0].f0a = (screen_w - 144) / 2;
    jn[0].f0e = jn[0].f0a + 62;
    jn[1].f0a = (screen_w - 144) / 2 + 82;
    jn[1].f0c = jn[0].f0c;
    jn[1].f0e = jn[1].f0a + 62;
    show_active_buttons();
    EMPTY_KEY_BUFFER();
    for (;;) {
        handle_mouse();
        if (KEYISPRESSED(1) || KEYISPRESSED(0x31)) {
            while (KEYISPRESSED(1) || KEYISPRESSED(0x31))
                ;
            WN_UNSET(&msg_wn);
            if (msg_clr_set) {
                SET_ASCII_FG_COLOR(fg);
                SET_ASCII_BK_COLOR(bk);
            }
            return 0;
        }
        if (KEYISPRESSED(0x1c) || KEYISPRESSED(0x41) || KEYISPRESSED(0x18) || KEYISPRESSED(0x24)) {
            while (KEYISPRESSED(0x1c) || KEYISPRESSED(0x41) || KEYISPRESSED(0x18) ||
                   KEYISPRESSED(0x24))
                ;
            WN_UNSET(&msg_wn);
            if (msg_clr_set) {
                SET_ASCII_FG_COLOR(fg);
                SET_ASCII_BK_COLOR(bk);
            }
            return 1;
        }
    }
}
