/* src/lib/rcbutton.c - WINLIB rcbutton.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\
   rcbutton.c). Nine of RRR.EXE's winlib rows in 0x2dcec-0x2e66b (reverse-engineering/
   analysis/rrr_libmap.tsv), in address order: init_mem_button_ 0x2dcec, INIT_BUTTON_INDEX 0x2ddf0,
   load_index_button_ 0x2e006, free_active_buttons_ 0x2e232, SET_BUTTON 0x2e2af,
   activate_xvga_buttons_ 0x2e369, ACTIVATE_BUTTONS 0x2e4af, show_active_buttons_ 0x2e555,
   handle_buttons_ 0x2e614.
   Also load_button_pcc 0x2de85 (2026-12-05: no REKEN twin, but Kleurboek's RKLEUR.EXE and
   Stedentocht's topo.exe have it byte for byte and name it; it was `load_mem_button` here before).
   NOT IN THIS FILE: the two gaps the TSV leaves unknown, 0x2e541-0x2e555 (20 bytes) and 0x2e66b-0x2e670 (5 bytes). Nothing else in
   0x2dcec-0x2e66b is not ours.

   CONFIRMED: WINLIB's capitalised entry points are `_pascal`. INIT_BUTTON_INDEX 0x2ddf0 uses no
   register parameter at all, its two parameters sit at [esp+0x10] and [esp+0xc] after
   `push esi; push edi`, and it ends in `ret 8` (0x2de82) - MATCHING.md section 2's rule for pascal
   calls, leftmost parameter at the higher address, callee cleans up. The uppercase names in the
   SOUNDLIB modules (INIT_FXS 0x1cb00, ...) look like the same style.
   CONFIRMED: several rc_error calls in this module bake the module name into the literal and pass
   one argument fewer than the format asks for. '%s(%d) : filename too big :%d is max.rcbutton.c'
   (0x548cb) is called with three pushes only - fmt, 0x53 = 83, 0x14 = 20 (0x2de07-0x2de10) - and the
   caller cleans 0xc, so the leading %s reads past the argument list. Adding "rcbutton.c" to the C
   costs one push and turns `add esp,0xc` into `add esp,0x10`: 17 rows to 9, and the two rows that
   were left went with it. '%s(%d) : load mem buton #%d failed.rcbutton.c' (0x5486d, 0x2dd61-0x2dd63
   pushes i, 0x32 = 50, fmt) and the #%d line-59 one (0x5489b) are the same shape. Only
   '%s(%d) : write to null button ptr' (0x5484b) really takes the file name.
   CONFIRMED: init_mem_button's two load calls are tested the other way round from what their message
   says. 0x2dd50 calls load_button_pcc, 0x2dd55 `add edx,ebx` (the counter, see below), 0x2dd57
   `test ax,ax`, 0x2dd5a `je 0x2dd0d` - a zero result continues quietly and a non-zero one prints
   "load mem buton #%d failed"; load_index_button's arm is the same (0x2dd6a-0x2dd73). So the C is
   `r = load_button_pcc(); i += type; if (r) rc_error(...)`, and the increment between the call and
   the test is what lets the game keep the result in AX (declaring the local and testing it the other
   way round makes WCC spill it and duplicate the increment: 55 rows against 30).
   Status at 2026-12-05: all nine written, six MATCH. INIT_BUTTON_INDEX 0x2ddf0, free_active_buttons_
   0x2e232, activate_xvga_buttons_ 0x2e369, ACTIVATE_BUTTONS 0x2e4af, handle_buttons_ 0x2e614 and
   init_mem_button 0x2dcec MATCH; load_index_button 0x2e006 13, SET_BUTTON 0x2e2af 10 and
   show_active_buttons_ 0x2e555 12 (src/nearmiss.txt).
   The module's CONST run is 0x54840-0x54c15 in the game; 779 of our 1013 bytes of literals sit where
   the game's do. 2026-12-05: with load_button_pcc 0x2de85 written (its 148 bytes of messages are
   0x54930-0x549c4) the run sits in place.
   CONFIRMED: the button record's field roles - SET_BUTTON 0x2e2af passes +0x0c/+0x0a as x/y and
   +0x10-+0x0c / +0x0e-+0x0a as w/h to draw_frame, and handle_buttons_ 0x2e614 compares its two
   parameters against +0x0a..+0x0e (first parameter, EAX) and +0x0c..+0x10 (second, EDX) and writes
   keystate[[+0x06]] = 1 and returns +0x06. So +0x06 is a key code, +0x08 the animation-table index,
   +0x0a y1, +0x0c x1, +0x0e y2, +0x10 x2.
   CONFIRMED: ferror() is Watcom's macro `(fp)->_flag & _SFERR` (H/STDIO.H 135, 252) and the FILE
   struct puts _flag at +0xc - every 'read/write error' call in this module is gated on
   `test byte [fp+0xc],0x20` (0x2e0a3, 0x2e0d7, 0x2e16a, 0x2e1df ...).
   CONFIRMED: load_button_pcc (0x2de85) takes the record pointer - both
   call sites reach it with the loop's record address already in EAX (0x2dd50, 0x2e576) and its body
   does `mov esi,eax; mov eax,[esi]; call xvga_src_fopen` 0x2de90-0x2de9c. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void rc_error(char *fmt, ...);                    /* 0x1be78, rctools.c */
extern FILE *xvga_src_fopen(char *name);                 /* 0x22c71, WINLIB fileio.c */
extern void xvga_src_fclose(FILE *fp);                   /* 0x22e32, WINLIB fileio.c (src/lib/fileio.c) */
extern void unpack_pcc_file_buffer(FILE *f, void *buf, int w);   /* 0x23607, WINLIB rcpcx.c */
extern int image_bytes;                                  /* 0x84dd8, RKLEUR's rcbutton.c `_image_bytes` */
extern char *file_path(char *path, const char *name);    /* 0x218e4, WINLIB filepath.c */

/* A button record. CONFIRMED from init_mem_button_: the records are 0x16 bytes (0x2dd10
   `imul eax,eax,0x16`), +0x00 is tested as a dword (0x2dd15) and read as a short (0x2dd83), +0x04
   is the type word the switch dispatches on, +0x08/+0x0a/+0x0c/+0x0e/+0x10 are shorts and +0x12 is
   a dword. The names are ours. */
typedef union { int all; short id; char *name; } button_id_u;   /* +0x00: init_mem_button tests the whole dword
                                                     (0x2dd15), the two ACTIVATE entry points and
                                                     SET_BUTTON use the low word (0x2e43d, 0x2e4ec,
                                                     0x2e2ba, 0x2e0c5) */
typedef struct {
    button_id_u u;  /* +0x00 */
    short  type;      /* +0x04: 0/1 memory, 2/3 indexed, 4 animation, 5 not shown */
    short  key;       /* +0x06, handle_buttons_'s keystate index */
    short  anim;      /* +0x08, index into the animation's image table */
    short  y1;        /* +0x0a */
    short  x1;        /* +0x0c */
    short  y2;        /* +0x0e */
    short  x2;        /* +0x10 */
    void  *bits;      /* +0x12 */
} button_s;                                              /* 0x16 */

short load_button_pcc(button_s *b);                     /* 0x2de85, below */
short load_index_button(button_s *b);                    /* 0x2e006, below */

/* The module's own globals (BSS), named after REKEN's rcbutton.c data globals (wdbg.py globals:
   _indexfile 2:0x274d8, _current_buttons 2:0x274ec, _imgfile 2:0x274f0, _store_file1 2:0x27504,
   _store_file2 2:0x27518, _max_current_buttons 2:0x2752c, _xvgalib 2:0x06fe8). STRONGLY SUPPORTED:
   the sizes and the runs agree - 20, 4, 20, 20, 20(24), 2 - and the roles come from our own bytes:
   INIT_BUTTON_INDEX writes the two names (0x84d98 imgfile, 0x84d84 indexfile), ACTIVATE_BUTTONS
   stores the record pointer into 0x84dac and the count into 0x84ddc, and the pending pair is what it
   hands back to INIT_BUTTON_INDEX. The only disagreement with REKEN is the order inside the run:
   RRR has the two name buffers first (indexfile, imgfile, current_buttons, store_file1, store_file2,
   max_current_buttons), REKEN has current_buttons between them. RRR's store_file2 also leaves 24
   bytes before the count where REKEN's entry is 20. `xvgalib` for 0x60a54 is SPECULATIVE (it is the
   flag that gates installing 'xvgalib.img'/'xvgalib.ind': ACTIVATE_BUTTONS runs INIT_BUTTON_INDEX
   and clears it when set, 0x2e4bf/0x2e4cb, activate_xvga_buttons_ sets it when clear, 0x2e382/0x2e3e0).
   The addresses are ours, from the loads and stores below. */
extern char      indexfile[20];          /* 0x84d84 */
extern char      imgfile[20];            /* 0x84d98 */
extern button_s *current_buttons;       /* 0x84dac */
extern char      store_file1[20];       /* 0x84db0 */
extern char      store_file2[24];       /* 0x84dc4 */
extern short     max_current_buttons;   /* 0x84ddc */
extern short     xvgalib;               /* 0x60a54 */

extern int   keystate[];          /* 0x804c0, src/rrr.h: 1 while a key (scancode) is down */
extern void *screen_buf;          /* 0x7f954, src/rrr.h */
extern void  draw_frame(void *dst, void *img, int x, int y, int w, int h);  /* 0x2425d */
extern int   mouse_on;            /* 0x80cf8, REKEN mouse.c `_mouse_on` (src/lib/mouse.c) */
extern void  set_bk_mouse(void);  /* 0x29790, hides the mouse sprite (src/lib/mouse.c) */
extern void  get_bk_mouse(void);  /* 0x297c1, draws it again */

/* 0x804bc: 8-byte records, +0x04 a pointer to a table of dwords whose +0x02 word is an image index.
   0x600d0: 12-byte records, +0x00 the sample/address, +0x04 and +0x06 offsets. Both names and both
   layouts are SPECULATIVE apart from those fields, which 0x2dd86-0x2ddd3 reads exactly this way. */
typedef struct { int a00; void *tab; } anim_rec;         /* 8 bytes */
typedef struct { void *bits; short w04; short w06; void *a08; } img_rec;   /* 12 bytes (0x2dda3 imul 0xc) */
extern anim_rec *xvga_anims;                             /* 0x804bc */
extern img_rec  *xvga_mem_images;                        /* 0x600d0 */

/* 0x2dcec. Walks the button array until a record's +0x00 is 0 and loads each one by its type:
   types 0, 3 and 5 are skipped (0x2dd1e-0x2dd31), 1 is a memory button (load_button_pcc), 2 an
   indexed button (load_index_button), 4 an animation button whose image is looked up through
   xvga_anims and xvga_mem_images. Anything else is skipped. The counter is a SHORT (DX): every read
   of it is `movsx eax,dx` (0x2dd0d, 0x2dd5c, 0x2dd75) and the error arguments print it that way.
   It returns 0x1f40 when nothing at all was loaded and 0 otherwise (0x2dddc-0x2ddea), so `i` here
   is a counter of processed records, not an index into an array. */
int init_mem_button(button_s *b)
{
    short i = 0;
    short r, type;

    if (!b)
        rc_error("%s(%d) : write to null button ptr", "rcbutton.c", 35);
    while (b[i].u.all) {
        if (b[i].type == 0 || b[i].type == 5 || b[i].type == 3) {
            i++;
            continue;
        }
        type = b[i].type;
        switch (type) {
        case 1:
            r = load_button_pcc(&b[i]);
            i += type;
            if (r)
                rc_error("%s(%d) : load mem buton #%d failed.rcbutton.c", 50, i - 1);
            break;
        case 2:
            r = load_index_button(&b[i]);
            i++;
            if (r)
                rc_error("%s(%d) : load index buton #%d failed.rcbutton.c", 59, i - 1);
            break;
        case 4:
            {
                short n = ((short *)xvga_anims[b[i].u.id].tab)[b[i].anim * 2 + 1];
                b[i].bits = xvga_mem_images[n].bits;
                b[i].y2 = b[i].y1 + xvga_mem_images[n].w04;
                b[i].x2 = b[i].x1 + xvga_mem_images[n].w06;
            }
            i++;
            break;
        }
    }
    return i == 0 ? 0x1f40 : 0;
}

/* 0x2ddf0. Both names are checked against 0x14 = 20 characters (`repne scasb` at 0x2ddfd and 0x2de21,
   WCC's strlen) and copied into two 20-byte buffers, 0x84d98 for the button file and 0x84d84 for the
   index file (0x2de64 and 0x2de3c; the copy loops are WCC's inline strcpy, two bytes per step).
   CONFIRMED: the order of the two checks says which name is which - the first check (0x2ddf2, line
   83, `filename too big`) is on the leftmost pascal parameter and its value goes to 0x84d98, the
   second (0x2de18, line 86, `indexfilename too big`) on the second one, which goes to 0x84d84. The
   buffers' names are ours; the addresses are from the loads at 0x2de40 and 0x2de5f. */
void _pascal INIT_BUTTON_INDEX(char *filename, char *indexfilename)
{
    char *d;

    if (strlen(filename) > 20)
        rc_error("%s(%d) : filename too big :%d is max.rcbutton.c", 83, 20);
    if (strlen(indexfilename) > 20)
        rc_error("%s(%d) : indexfilename too big :%d is max.rcbutton.c", 86, 20);
    d = (char *)0x84d84;
    strcpy(d, indexfilename);
    d = (char *)0x84d98;
    strcpy(d, filename);
}

/* 0x2de85. load_button_pcc (CONFIRMED: RKLEUR's and topo's rcbutton.c `load_button_pcc_`, 385 bytes
   byte-identical). Loads a button's picture from its own PCC file, named by the record's +0x00: reads
   the 128-byte PCX header, sets the far corners from the image size, allocates (w+3)*(h+3) bytes and,
   for a version-5 file whose byte at end-769 is the 256-colour palette marker 12, unpacks it. It ends
   in init_mem_button's epilogue (0x2e001 `jmp 0x2ddea`), so it is in this object. */
short load_button_pcc(button_s *b)
{
    int w;
    int h;
    unsigned char hdr[0x80];
    FILE *f;

    if (b == NULL)
        rc_error("%s(%d) : write to null button ptr", "rcbutton.c", 102);
    if ((f = xvga_src_fopen(b->u.name)) == NULL)
        rc_error("%s(%d) : could not load file <%s> in rcs.img", "rcbutton.c", 108, b->u.name);
    fread(hdr, 0x80, 1, f);
    if (ferror(f)) {
        xvga_src_fclose(f);
        return 0x3e9;
    }
    w = *(short *)&hdr[8] - *(short *)&hdr[4] + 1;
    h = *(short *)&hdr[10] - *(short *)&hdr[6] + 1;
    b->x2 = b->x1 + h;
    b->y2 = b->y1 + w;
    b->bits = malloc((w + 3) * (h + 3));
    if (b->bits == NULL)
        rc_error("%s(%d) : memory overlfow error :%ld bytes", "rcbutton.c", 129, (w + 3) * (h + 3));
    if (hdr[0] == 10 && hdr[1] == 5 && fseek(f, -769, SEEK_END) == 0) {
        if (fgetc(f) == 12) {
            fseek(f, 128, SEEK_SET);
            image_bytes = *(short *)&hdr[0x42];
            unpack_pcc_file_buffer(f, b->bits, w);
        } else
            rc_error("%s(%d) : read/write error.", "rcbutton.c", 144, (w + 3) * (h + 3));
    }
    xvga_src_fclose(f);
    return 0;
}

/* 0x2e006. Reads the button's image out of the image file at the offset the index file gives.
   CONFIRMED from the reads: the index file entry for a button is a dword at id*4-2 (0x2e0c5-0x2e0d2
   `movsx edx,[esi]; shl edx,2; sub edx,2; fseek(idx,edx,0)`), the image file then holds a dword at
   that offset (0x2e0f9-0x2e117: fread 4 bytes, then fseek(img, that dword, 0)) and the two shorts
   below it are the image's width and its size in bytes: `width * size` is what is malloc'ed and what
   fread reads (0x2e142-0x2e199, 0x2e1c3-0x2e1da), and the two shorts are added to x1/y1 to give
   x2/y2 (0x2e201-0x2e215). The first 2-byte read of the index file (0x2e098 `lea eax,[esp+8]`) sits
   before that fseek and is only ever read back in the OOM message (0x2e1a6), where it is printed as
   `width`. The two 'could open' messages are the same literal printed twice in the source - the game
   keeps two copies, 0x549e9 and 0x54a0b. It always returns 0 (0x2e227 `xor eax,eax`); the callers
   still test AX. */
short load_index_button(button_s *b)
{
    short  depth;             /* [esp+8], the index file's first word */
    short  width;             /* [esp+4] */
    short  size;              /* [esp+0xc], the image size in bytes */
    long   where;             /* [esp] */
    FILE  *img, *idx;

    if (!b)
        rc_error("%s(%d) : write to null button ptr", "rcbutton.c", 168);
    img = fopen(imgfile, "rb");
    if (!img)
        rc_error("%s(%d) : could open img file <%s>", "rcbutton.c", 174, imgfile);
    idx = fopen(indexfile, "rb");
    if (!idx)
        rc_error("%s(%d) : could open img file <%s>", "rcbutton.c", 181, indexfile);
    fread(&depth, 1, 2, idx);
    if (ferror(idx))
        rc_error("%s(%d) : read/write error in indexfile <%s>", "rcbutton.c", 191, indexfile);
    fseek(idx, b->u.id * 4 - 2, SEEK_SET);
    if (ferror(idx))
        rc_error("%s(%d) : read/write error in indexfile <%s>", "rcbutton.c", 202, indexfile);
    fread(&where, 1, 4, idx);
    fseek(img, where, SEEK_SET);
    fread(&width, 1, 2, img);
    fread(&size, 1, 2, img);
    if (width * size <= 0)
        rc_error("%s(%d) : size of button image is zero or negative", "rcbutton.c", 215);
    if (ferror(img))
        rc_error("%s(%d) : read/write error in button", "rcbutton.c", 218);
    b->bits = malloc(width * size);
    if (!b->bits)
        rc_error("%s(%d) : memory overflow error width %d , depth %d", "rcbutton.c", 223,
                 depth, size);
    fread(b->bits, 1, width * size, img);
    if (ferror(img))
        rc_error("%s(%d) : read/write error in imagefile <%s>", "rcbutton.c", 233, imgfile);
    b->x2 = b->x1 + size;
    b->y2 = b->y1 + width;
    fclose(img);
    fclose(idx);
    return 0;
}

/* 0x2e232. Frees the image of every memory button (type 1) in the array. Both empty-array messages
   are the same literal written twice (0x54b3a, 0x54b67) and both do name the file. */
void free_active_buttons(void)
{
    short i;

    if (!current_buttons)
        rc_error("%s(%d) : attempt to free empty button buffer", 258, "rcbutton.c");
    if (!max_current_buttons)
        rc_error("%s(%d) : attempt to free empty button buffer", 261, "rcbutton.c");
    for (i = 0; i < max_current_buttons; i++) {
        if (current_buttons[i].type == 1) {
            free(current_buttons[i].bits);
            current_buttons[i].bits = 0;
        }
    }
}

/* 0x2e2af. One button to the screen buffer. Its four corner fields are what draw_frame gets:
   (x1, y1) = +0x0c/+0x0a and (w, h) = (+0x10-+0x0c, +0x0e-+0x0a), pushed as draw_frame's fifth and
   sixth arguments (0x2e343, 0x2e34a) with dst/img/x/y in EAX/EDX/ECX/EBX. A type-4 button re-looks
   up its image here, three times through xvga_mem_images (0x2e2d7, 0x2e2e3, 0x2e2f6) rather than
   through one pointer. */
void _pascal SET_BUTTON(button_s *b)
{
    if (b->type == 4) {
        int n = ((short *)xvga_anims[b->u.id].tab)[b->anim * 2 + 1];

        b->bits = xvga_mem_images[n].bits;
        b->y2 = b->y1 + xvga_mem_images[n].w04;
        b->x2 = b->x1 + xvga_mem_images[n].w06;
    }
    if (!b->bits)
        rc_error("%s(%d) : attempting to read NULL button to screen", "rcbutton.c", 284);
    if (mouse_on)
        set_bk_mouse();
    draw_frame(screen_buf, b->bits, b->x1, b->y1, b->x2 - b->x1, b->y2 - b->y1);
    if (mouse_on)
        get_bk_mouse();
}

/* 0x2e369. Installs the two file names once (0x60a54), by running WINLIB file_path over the
   defaults 'xvgalib.img'/'xvgalib.ind', and counts the array. Its epilogue is load_index_button's
   (0x2e4a4 `add esp,0x124; jmp 0x2e22c`), so the two are in one object. CONFIRMED: the two
   _MAX_PATH (144, H/STDLIB.H 217 - 0x90+0x90 is the whole 0x124 frame) buffers are locals, the
   counter [esp+0x120] is the first declaration. The two strcpy's of the pending names keep their
   destination pushed across the inline copy (0x2e396/0x2e3af, 0x2e3bf/0x2e3d8). */
void activate_xvga_buttons(button_s *b)
{
    short n = 0;
    char  img_path[_MAX_PATH], ind_path[_MAX_PATH];

    if (!xvgalib) {
        strcpy(store_file1, imgfile);
        strcpy(store_file2, indexfile);
        xvgalib = 1;
        INIT_BUTTON_INDEX(file_path(img_path, "xvgalib.img"),
                          file_path(ind_path, "xvgalib.ind"));
    }
    if (!b) {
        max_current_buttons = 0;
        current_buttons = b;
        rc_error("%s(%d) : attempting to activate NULL buttons", "rcbutton.c", 325);
    } else {
        while (b[n].u.id) {
            n++;
            if (n > 90)
                rc_error("%s(%d) : passed internal safety barrier", "rcbutton.c", 333);
        }
        if (n < 0)
            rc_error("%s(%d) : impossible value", "rcbutton.c", 339);
        current_buttons = b;
        max_current_buttons = n;
    }
}

/* 0x2e4af. The pascal entry point of the two: same count loop as activate_xvga_buttons_, with the
   names taken from the pending pair. CONFIRMED: the `mov word [0x60a54],si` sits between the two
   pushes and the call (0x2e4cb-0x2e4d2), so the source clears the flag in front of the call.
   CONFIRMED: the guard is on the flag being SET (0x2e4bf `je` past the block), and this function's
   `impossible value` test is `i <= 0` where activate_xvga_buttons_'s is `n < 0` (0x2e513 jg against
   0x2e477 jge). */
void _pascal ACTIVATE_BUTTONS(button_s *b)
{
    short i = 0;

    if (xvgalib) {
        xvgalib = 0;
        INIT_BUTTON_INDEX(store_file1, store_file2);
    }
    if (!b) {
        max_current_buttons = 0;
    } else {
        while (b[i].u.id) {
            i++;
            if (i > 90)
                rc_error("%s(%d) : passed internal safety barrier", "rcbutton.c", 369);
        }
        if (i <= 0)
            rc_error("%s(%d) : impossible value", "rcbutton.c", 375);
        max_current_buttons = i;
    }
    current_buttons = b;
}

/* 0x2e555. Draws every active button: memory buttons (type 0) and indexed ones (type 3) are loaded
   here, drawn and freed again, type 5 is skipped, anything else is only drawn. CONFIRMED: the source
   writes the SET_BUTTON/free/zero tail out twice (one copy per arm), WCC merges the second into the
   first (0x2e5d7 `je 0x2e598`), and one `continue` to a single shared tail costs 31 rows. Its tail
   jumps into init_mem_button's return selection (0x2e609/0x2e60f). */
int show_active_buttons(void)
{
    short i;

    for (i = 0; i < max_current_buttons; i++) {
        if (current_buttons[i].type == 0) {
            if (load_button_pcc(&current_buttons[i]))
                rc_error("%s(%d) : read/write error for button <%d>", "rcbutton.c", 402, i);
            SET_BUTTON(&current_buttons[i]);
            free(current_buttons[i].bits);
            current_buttons[i].bits = 0;
        } else if (current_buttons[i].type == 3) {
            if (load_index_button(&current_buttons[i]))
                rc_error("%s(%d) : read/write error for button <%d>", "rcbutton.c", 414, i);
            SET_BUTTON(&current_buttons[i]);
            free(current_buttons[i].bits);
            current_buttons[i].bits = 0;
        } else if (current_buttons[i].type != 5) {
            SET_BUTTON(&current_buttons[i]);
        }
    }
    return i ? 0 : 0x1f40;
}

/* 0x2e614. A mouse click: the first parameter (EAX, compared against y1/y2) is the y coordinate and
   the second (EDX, against x1/x2) the x; a hit presses the button's key and returns it. */
short handle_buttons(short y, short x)
{
    short i;

    for (i = 0; i < max_current_buttons; i++) {
        if (y >= current_buttons[i].y1 && y <= current_buttons[i].y2 &&
            x >= current_buttons[i].x1 && x <= current_buttons[i].x2) {
            keystate[current_buttons[i].key] = 1;
            return current_buttons[i].key;
        }
    }
    return 0;
}
