/* src/lib/int9v2.c - WINLIB int9v2.c (REKEN's debug info names it C:\PROTMOD\WINLIB\mgl2\fg2\
   int9v2.c): the keyboard interrupt. All six of its rows in RRR.EXE, 0x2698a-0x26af5
   (reverse-engineering/analysis/rrr_libmap.tsv), in address order: EMPTY_KEY_BUFFER 0x2698a,
   USE_KEYBUFFER 0x269b1, newint9_ 0x269c9, INSTALLINT9 0x26a38, UNINSTALLINT9 0x26a73,
   KEYISPRESSED 0x26a9e. Nothing else in the range.

   CONFIRMED: the globals, from REKEN's debug info (wdbg.py globals, module 45) and REKEN's own
   copies of these functions, whose fixups land on them: _DATA _mouse_keys_restore, _read_keys_int9,
   _use_old_int9p, _installed (REKEN 0x46ff8-0x47004, RRR 0x600dc-0x600e8, the same order, 1, 1, 0,
   0 in the game's _DATA), _BSS _mouse_keys[256], _keys[256], _oldvect (REKEN 0x67530, 0x67930,
   0x67d30; RRR 0x804c0, 0x808c0, 0x80cc0). So the array src/rrr.h calls `keystate` (0x804c0) is
   WINLIB's _mouse_keys: the keys the mouse (handle_mouse_), the buttons and the joystick press,
   which KEYISPRESSED clears on reading when _mouse_keys_restore is set; the interrupt's own make/
   break state is _keys (0x808c0), read only while _read_keys_int9 is set. */

#include <dos.h>
#include <conio.h>

int mouse_keys_restore = 1;                  /* 0x600dc */
int read_keys_int9 = 1;                      /* 0x600e0 */
int use_old_int9p = 0;                       /* 0x600e4: chain to the BIOS handler too */
int installed = 0;                           /* 0x600e8 */

int mouse_keys[256];                         /* 0x804c0 (src/rrr.h's keystate) */
int keys[256];                               /* 0x808c0 */
void (__interrupt __far *oldvect)();         /* 0x80cc0 */

/* 0x2698a */
void __pascal EMPTY_KEY_BUFFER(void)
{
    short i;

    for (i = 0; i < 256; i++)
        keys[i] = mouse_keys[i] = 0;
}

/* 0x269b1 */
void __pascal USE_KEYBUFFER(int flag)
{
    if (!flag)
        EMPTY_KEY_BUFFER();
    use_old_int9p = flag;
}

/* 0x269c9. The scan code from port 0x60: a make code sets keys[code], a break code clears
   keys[code - 0x80] (0x26a09 folds the -0x80 into the displacement, 0x806c0). */
void __interrupt __far newint9(void)
{
    unsigned char c, t;

    if (use_old_int9p)
        (*oldvect)();
    c = inp(0x60);
    if (c < 0x80)
        keys[c] = 1;
    else
        keys[c - 0x80] = 0;
    if (c) {
        t = inp(0x61);
        outp(0x61, t | 0x80);
        outp(0x61, t);
        outp(0x20, 0x20);
    }
}

/* 0x26a38 */
void __pascal INSTALLINT9(void)
{
    if (!installed) {
        oldvect = _dos_getvect(9);
        _dos_setvect(9, newint9);
    }
    installed = 1;
}

/* 0x26a73 */
void __pascal UNINSTALLINT9(void)
{
    if (installed) {
        _dos_setvect(9, oldvect);
        installed = 0;
    }
}

/* 0x26a9e. src/ calls it key_pressed (src/rrr.h). */
int __pascal KEYISPRESSED(short key)
{
    if (key < 0 || key >= 256)
        return 0;
    if (read_keys_int9 && keys[key])
        return 1;
    if (mouse_keys[key]) {
        if (mouse_keys_restore)
            mouse_keys[key] = 0;
        return 1;
    }
    return 0;
}
