/* fileio.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\fileio.c): the game's data/resource files.
   Only one function of this module is byte-identical to REKEN's copy in RRR.EXE: xvga_src_fclose
   0x231bf-0x231d7, the module's only `winlib` row in rrr_libmap.tsv. REKEN's debug info writes the
   name `xvga_src_fclose_`; the trailing `_` is WCC's register-call decoration, so the C name has
   none. The rest of fileio.c in RRR.EXE is RRR's own variant - rows "davilex-diff" 0x22ab5-0x22e32
   and 0x22ec9-0x231bf, plus the unnamed row 0x231d7-0x23227 right after it - out of scope for Q7.
   Lower-case names ending in `_` are Watcom register calls: the first argument in EAX, and WCC saves
   the argument registers the body clobbers (here push ebx / push edx at 0x231bf-0x231c0). */
#include <stdio.h>

/* SPECULATIVE (the name and which slot): REKEN's debug info names fileio.c's module globals
   _file_begin_pos, _data_fp, _file_end_pos, _res_fp, _files in that order; RRR.EXE's fileio.c code
   (0x22ec9-0x23226) uses a 20-byte block at 0x7fca4-0x7fcb7 read in that order (0x7fca4 is fseek's
   offset at 0x231a1 and 0x7fcb4 is compared as a word at 0x2315d), and 0x7fcb0 is the FILE* it seeks
   (0x231a5) and closes. The other block at 0x7fc90-0x7fca0 belongs to RRR's first fileio variant. */
extern FILE *res_fp;      /* 0x7fcb0, REKEN's _res_fp */

void xvga_src_fclose(FILE *fp)
{
    if (fp->_handle != res_fp->_handle)
        fclose(fp);
}
