/* filepath.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\filepath.c): which drive the game's
   data files are on. All four functions the siblings' debug info (RKLEUR, topo, REKEN) names for
   filepath.c, in address order: get_cd_drive 0x217b9, is_cdrom_drive 0x217bf (a 5-row near miss,
   see its note), locate_cd_rom 0x21815 (RRR's own variant, rrr_libmap's `unknown` row) and
   file_path 0x218e4, then the module's _DATA. REKEN writes the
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
/* filepath.c's _DATA, 0x60038-0x60044: the siblings' `_cd_directory`, then two message pointers of
   RRR's own (their names are SPECULATIVE) that locate_cd_rom prints. */
char *cd_directory = "";                                    /* 0x60038 */
char *cd_not_found_msg = "CD-ROM drive niet gevonden!\n";   /* 0x6003c */
char *cd_wrong_msg = "Incorrecte CD-ROM gevonden!\n";       /* 0x60040 */

extern int access(const char *path, int mode);  /* 0x2e967, clib */
extern void exit(int status);                   /* 0x20cf1, clib (a register call) */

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
/* 0x217b9 (RKLEUR/topo/REKEN filepath.c get_cd_drive_, first in the module). */
char get_cd_drive(void)
{
    return cd_drive[0];
}

/* short: locate_cd_rom tests the result with `cmp ax,1` (0x21884); the function's own bytes are
   the same either way. */
short is_cdrom_drive(unsigned char drive)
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

/* 0x21815, locate_cd_rom_ (the siblings' third filepath.c function; RRR's own variant). Finds the
   drive holding dir\name: NOCD in the environment names it, otherwise drives C to Y are tried with
   access(). No CD-ROM drive, or the file not on the first one, ends the program. The `return`
   after the first exit(1) is what lets WCC share one printf/exit tail between the two messages
   (0x218b1 `push [cd_wrong_msg]; jmp 0x218c6`); without it the loop's copy is not merged
   (21 rows), and an if/else around the access() test matches as well. */
void locate_cd_rom(char *dir, char *name)
{
    char path[144];
    unsigned char d;

    if (dir) {
        cd_directory = dir;
        sprintf(path, "x:%s\\%s", dir, name);
    } else {
        cd_directory = "\\";
        sprintf(path, "x:\\%s", name);
    }
    if (getenv("NOCD")) {
        cd_drive[0] = *getenv("NOCD");
        return;
    }
    for (d = 'C'; d < 'Z'; d++) {
        if (is_cdrom_drive(d) == 1) {
            cd_drive[0] = d;
            path[0] = d;
            debugmsg("cdromcheckname=%s\n", path);
            if (!access(path, 0))
                return;
            printf("%s\n", cd_wrong_msg);
            exit(1);
            return;
        }
    }
    printf("%s\n", cd_not_found_msg);
    exit(1);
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
