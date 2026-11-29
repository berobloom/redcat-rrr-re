/* filepath.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\filepath.c): which drive the game's
   data files are on. Its two `winlib` rows in rrr_libmap.tsv (RRR.EXE's bytes equal REKEN's copy):
   is_cdrom_drive 0x217bf-0x21815 - a 5-row near miss, see its note - and file_path
   0x218e4-0x2198f, MATCH. REKEN's debug info names four functions for filepath.c; the other two,
   get_cd_drive and locate_cd_rom, are RRR's own variants in RRR.EXE (row "davilex-diff"
   0x21815-0x218e4, which writes the two globals below) and are not in this file. REKEN writes the
   names with WCC's register-call decoration (`is_cdrom_drive_`), so the C names have none. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/* Watcom's character-class table: CLIB3R.LIB module `istable` (CONST2, 257 bytes), which clib's own
   ctype modules reach through the EXTDEF `__IsTable` (CONFIRMED: isalpha/isalnum/isdigit in
   CLIB3R.LIB all carry that fixup). Entry i holds the classes of character i-1, hence the +1 index
   here; _UPPER|_LOWER = 0x40|0x80 (H/CTYPE.H). */
extern char __IsTable[];                    /* 0x551e0 */

/* SPECULATIVE names: REKEN's debug info names filepath.c's globals `_cd_drive` and `_cd_directory`;
   in RRR.EXE the davilex-diff function 0x21815-0x218e3 writes a byte at 0x7f96c (get_cd_drive
   stores the drive letter) and a pointer at 0x60038 (0x21845 stores the CONST 0x52bf3), and
   file_path 0x21959/0x2195f reads them back as _makepath's drive and dir. */
extern char cd_drive[];                     /* 0x7f96c */
extern char *cd_directory;                  /* 0x60038 */

extern void debugmsg(const char *fmt, ...);  /* 0x1f063, WINLIB rctools.c; cdecl (pushed args) */

/* INT 2Fh multiplex calls, inline: nothing in RRR.EXE's own C range does an `int`, so WINLIB does
   it here (0x217e8-0x217ef and 0x217f7-0x217fe). SPECULATIVE spelling - the game's bytes are
   `mov eax,0x1500; xor ebx,ebx; int 0x2f; mov eax,ebx` and `mov eax,0x150b; mov ecx,edi;
   int 0x2f`; a `parm [eax] [ebx] value [ebx]` aux instead tests EBX directly (no `mov eax,ebx`),
   and no aux that keeps EDI live leaves the drive number in EDI. */
int ifs_multiplex(void);
#pragma aux ifs_multiplex = "mov eax, 0x1500" "xor ebx, ebx" "int 0x2f" "mov eax, ebx" value [eax] modify [eax ecx edx edi];
int ifs_drive_types(int fn, int drive);
#pragma aux ifs_drive_types = "int 0x2f" parm [eax] [ecx] value [eax] modify [ebx ecx edx];

/* differs: 5 rows, all the drive number's register and its `sub` - the game has
   `movzx edi,dl; sub edi,0x41` before the first INT 2F and uses EDI; we get ESI and the `sub` after
   the call. Tried 2026-11-29 (.work/pi/is_cdrom_drive/v.py, v2.py, v3.py, v4.py, psweep 120 orders):
   the `(unsigned char)(d + 1)` cast (17 -> 11, kept), the aux body copy `mov eax,ebx` (11 -> 5,
   kept), aux `modify` lists +esi/+ebx/+edi/exact (5-14), `int n`/`unsigned int n`/`char n`,
   declaration order, `d - 'A'` as the call argument (8), `parm [edi]` with `n` passed (compile
   error), if/else arm order, `if (r != 0)`, `int r` with `(unsigned int)r <= 0`. */
int is_cdrom_drive(unsigned char drive)
{
    unsigned char d;
    unsigned int r;
    int n;

    d = toupper(drive);
    if (!(__IsTable[(unsigned char)(d + 1)] & 0xc0))
        return 0;
    n = d - 'A';
    r = ifs_multiplex();
    if (r)
        r = ifs_drive_types(0x150b, n);
    else
        r = -1;
    if (r <= 0)
        return 0;
    return 1;
}

char *file_path(char *path, const char *name)
{
    char drive[_MAX_DRIVE], dir[_MAX_DIR], fname[_MAX_FNAME], ext[_MAX_EXT];
    FILE *fp;

    _splitpath(name, drive, dir, fname, ext);
    _makepath(path, "", "", fname, ext);
    debugmsg("path=%s\n", path);
    fp = fopen(path, "r");
    if (!fp) {
        _makepath(path, cd_drive, cd_directory, fname, ext);
        debugmsg("failed goto path=%s\n", path);
    } else if (fp) {
        fclose(fp);
    }
    return path;
}
