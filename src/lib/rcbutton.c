/* src/lib/rcbutton.c - WINLIB rcbutton.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\
   rcbutton.c). Nine of RRR.EXE's winlib rows in 0x2dcec-0x2e66b (reverse-engineering/
   analysis/rrr_libmap.tsv), in address order: init_mem_button_ 0x2dcec, INIT_BUTTON_INDEX 0x2ddf0,
   load_index_button_ 0x2e006, free_active_buttons_ 0x2e232, SET_BUTTON 0x2e2af,
   activate_xvga_buttons_ 0x2e369, ACTIVATE_BUTTONS 0x2e4af, show_active_buttons_ 0x2e555,
   handle_buttons_ 0x2e614.
   NOT IN THIS FILE: 0x2de85-0x2e006 (385 bytes, the `davilex-diff` row - RRR's own variant of
   load_mem_button, no REKEN twin, out of scope per QUEUE Q7) and the two gaps the TSV leaves
   unknown, 0x2e541-0x2e555 (20 bytes) and 0x2e66b-0x2e670 (5 bytes). Nothing else in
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
   says. 0x2dd50 calls load_mem_button, 0x2dd55 `add edx,ebx` (the counter, see below), 0x2dd57
   `test ax,ax`, 0x2dd5a `je 0x2dd0d` - a zero result continues quietly and a non-zero one prints
   "load mem buton #%d failed"; load_index_button's arm is the same (0x2dd6a-0x2dd73). So the C is
   `r = load_mem_button(); i += type; if (r) rc_error(...)`, and the increment between the call and
   the test is what lets the game keep the result in AX (declaring the local and testing it the other
   way round makes WCC spill it and duplicate the increment: 55 rows against 30).
   Status at 2026-11-30: two of the nine written. INIT_BUTTON_INDEX 0x2ddf0 MATCH; init_mem_button
   0x2dcec is open at 30 rows (src/nearmiss.txt); load_index_button, free_active_buttons_, SET_BUTTON,
   activate_xvga_buttons_, ACTIVATE_BUTTONS, show_active_buttons_ and handle_buttons_ are not written
   yet. The module's CONST is IDENTICAL at 0x54840 (240 bytes, the five strings used so far). */

#include <stdio.h>
#include <string.h>

extern void rc_error(char *fmt, ...);                    /* 0x1be78, rctools.c */
extern short load_mem_button(void);                      /* 0x2de85, the davilex-diff variant */
extern short load_index_button();                /* 0x2e006, below; button_s is defined below */

/* A button record. CONFIRMED from init_mem_button_: the records are 0x16 bytes (0x2dd10
   `imul eax,eax,0x16`), +0x00 is tested as a dword (0x2dd15) and read as a short (0x2dd83), +0x04
   is the type word the switch dispatches on, +0x08/+0x0a/+0x0c/+0x0e/+0x10 are shorts and +0x12 is
   a dword. The names are ours. */
typedef struct {
    int    id;        /* +0x00, tested as a dword and read as a short */
    short  type;      /* +0x04 */
    short  a06;       /* +0x06 */
    short  a08;
    short  a0a;
    short  a0c;
    short  a0e;
    short  a10;
    void  *bits;      /* +0x12 */
} button_s;                                              /* 0x16 */

/* 0x804bc: 8-byte records, +0x04 a pointer to a table of dwords whose +0x02 word is an image index.
   0x600d0: 12-byte records, +0x00 the sample/address, +0x04 and +0x06 offsets. Both names and both
   layouts are SPECULATIVE apart from those fields, which 0x2dd86-0x2ddd3 reads exactly this way. */
typedef struct { int a00; void *tab; } anim_rec;         /* 8 bytes */
typedef struct { void *bits; short w04; short w06; void *a08; } img_rec;   /* 12 bytes (0x2dda3 imul 0xc) */
extern anim_rec *xvga_anims;                             /* 0x804bc */
extern img_rec  *xvga_mem_images;                        /* 0x600d0 */

/* 0x2dcec. Walks the button array until a record's +0x00 is 0 and loads each one by its type:
   types 0, 3 and 5 are skipped (0x2dd1e-0x2dd31), 1 is a memory button (load_mem_button), 2 an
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
    while (b[i].id) {
        if (b[i].type == 0 || b[i].type == 5 || b[i].type == 3) {
            i++;
            continue;
        }
        type = b[i].type;
        switch (type) {
        case 1:
            r = load_mem_button();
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
                int   n = ((short *)xvga_anims[(short)b[i].id].tab)[(short)b[i].a08 * 2 + 1];
                img_rec *im = &xvga_mem_images[n];
                b[i].bits = im->bits;
                b[i].a0e = b[i].a0a + im->w04;
                b[i].a10 = b[i].a0c + im->w06;
            }
            i++;
            break;
        }
    }
    return i ? 0 : 0x1f40;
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
