/* fileio.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\fileio.c; Stedentocht's copy is D:\doslib\
   fileio.c): the image data read through one resource file. RRR.EXE links two modules called
   fileio.c - this one, 0x22ab5-0x22ec9, and SOUNDLIB's (src/lib/sfileio.c), 0x22ec9-0x23227. This one
   is 0x414 bytes, the size of Stedentocht's topo.exe D:\doslib\fileio.c, whose debug info names its six
   functions in this order: init_fileio_, xvga_src_fseek_, xvga_src_filelength_, xvga_src_fopen_,
   xvga_src_fclose_, exit_fileio_ (research/discoveries.md "Sibling Davilex titles"; rrr_libmap.tsv
   gives xvga_src_fseek and xvga_src_filelength as RKLEUR byte matches, xvga_src_fopen and
   xvga_src_fclose as topo's). Register calls (-3r), the arguments in EAX, EDX, EBX, ECX.
   The resource file `res_fp` holds a word count and then 24-byte entries (a 20-byte name and the
   dword offset of that file in the data file `data_fp`); xvga_src_fopen finds a name there and hands
   out data_fp, positioned at the file's start, with begin/end kept for the seeks. Without
   init_fileio the files are opened from disk. */
#include <stdio.h>
#include <string.h>
#include <io.h>

/* The module's globals, named and ordered as topo's D:\doslib\fileio.c debug info gives them
   (`_fileopened` in the initialised data, then `_file_begin_pos`, `_file_end_pos`, `_data_fp`,
   `_res_fp`, `_files` in a 0x14-byte run): RRR's code uses the word at 0x6006c and the run at
   0x7fc90 in the same roles (CONFIRMED by use: init_fileio stores the first fopen, which it reads the
   count from, in 0x7fc9c and the count in 0x7fca0). */
extern short fileopened;        /* 0x6006c */
extern long  file_begin_pos;    /* 0x7fc90 */
extern long  file_end_pos;      /* 0x7fc94 */
extern FILE *data_fp;           /* 0x7fc98 */
extern FILE *res_fp;            /* 0x7fc9c */
extern short files;             /* 0x7fca0 */

extern void rc_error(char *fmt, ...);         /* 0x1be78, rctools.c */
extern void debugmsg(const char *fmt, ...);   /* 0x1f063, rctools.c */

/* 0x22ab5. Open the resource and data files; 1000 when already open or when one does not open. */
int init_fileio(char *res, char *data)
{
    if (fileopened) {
        rc_error("%s(%d) : resource files already opened", "fileio.c", 18);
        return 1000;
    }
    if ((res_fp = fopen(res, "rb")) == NULL) {
        rc_error("%s(%d) : could not open <%s>", "fileio.c", 25, res);
        return 1000;
    }
    fileopened++;
    fread(&files, 2, 1, res_fp);
    if ((data_fp = fopen(data, "rb")) == NULL) {
        rc_error("%s(%d) : could not open <%s>", "fileio.c", 33, data);
        return 1000;
    }
    fileopened++;
    return 0;
}

/* 0x22b58. fseek within the current file of data_fp; any other file is seeked as itself. */
int xvga_src_fseek(FILE *fp, long offset, short whence)
{
    long pos;

    if (fp->_handle != data_fp->_handle) {
        debugmsg("no copy\n");
        return fseek(fp, offset, whence);
    }
    pos = file_begin_pos + offset;
    switch (whence) {
    case SEEK_CUR:
        return fseek(data_fp, pos, SEEK_SET);
    case SEEK_SET:
        if (pos > file_end_pos || pos < file_begin_pos) {
            rc_error("%s(%d) : fseeking past end or begin of file!", "fileio.c", 65);
            return 1001;
        }
        return fseek(data_fp, pos, SEEK_SET);
    case SEEK_END:
        if (file_end_pos + offset > file_end_pos) {
            rc_error("%s(%d) : fseeking past end file! (%d,%d,%d)", "fileio.c", 74, file_begin_pos, file_end_pos, offset);
            return 1001;
        }
        return fseek(data_fp, file_end_pos + offset, SEEK_SET);
    }
    return 0;
}

/* 0x22c2a. */
long xvga_src_filelength(FILE *fp)
{
    if (!fileopened)
        rc_error("%s(%d) : attempt at reading unopened file length", "fileio.c", 90);
    if (fp->_handle == data_fp->_handle)
        return file_end_pos - file_begin_pos;
    return filelength(fp->_handle);
}

/* 0x22c71. */
FILE *xvga_src_fopen(char *name)
{
    char entry[20];
    short i;
    FILE *f;

    if (!fileopened) {
        if ((f = fopen(name, "rb")) == NULL) {
            debugmsg(" %s(%d)  : file open failed [%s]\n", "fileio.c", 114, name);
            return NULL;
        }
        debugmsg(" %s(%d)  : file open succeeded [%s]\n", "fileio.c", 117, name);
        return f;
    }
    rewind(res_fp);
    fread(&files, 2, 1, res_fp);
    for (i = 0; i < files; i++) {
        fread(entry, 20, 1, res_fp);
        fread(&file_begin_pos, 1, 4, res_fp);
        if (stricmp(entry, name) == 0) {
            if (i < files - 1) {
                fread(entry, 20, 1, res_fp);
                fread(&file_end_pos, 1, 4, res_fp);
            } else
                file_end_pos = filelength(data_fp->_handle);
            break;
        }
    }
    if (i == files) {
        if ((f = fopen(name, "rb")) == NULL) {
            debugmsg(" %s(%d)  : file open failed [%s]\n", "fileio.c", 143, name);
            return NULL;
        }
        debugmsg(" %s(%d)  : file open succeeded [%s]\n", "fileio.c", 146, name);
        return f;
    }
    debugmsg(" %s(%d)  : file open succeeded [%s] %d/%d pos %d %d %d\n", "fileio.c", 160, name, i, files,
             file_begin_pos, data_fp->_handle, fseek(data_fp, file_begin_pos, SEEK_SET));
    return data_fp;
}

/* 0x22e32. Closing the data file only copies the FILE back (0x22e66 `rep movsd` + `movsw`, 26 bytes). */
void xvga_src_fclose(FILE *fp)
{
    if (fileopened && fp->_handle == data_fp->_handle) {
        debugmsg("closing copying..\n");
        *data_fp = *fp;
    } else
        fclose(fp);
}

/* 0x22e79. The two messages get only their format, no file or line (0x22e8f, 0x22eb2: one push). */
void exit_fileio(void)
{
    if (fileopened > 0)
        fclose(res_fp);
    else
        rc_error("%s(%d) : closing unopened file?");
    if (fileopened > 1)
        fclose(data_fp);
    else
        rc_error("%s(%d) : closing unopened file?");
    fileopened = 0;
}
