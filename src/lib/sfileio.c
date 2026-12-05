/* sfileio.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\fileio.c): the sound samples read through
   one resource file. Its own name is fileio.c, like WINLIB's (src/lib/fileio.c); the file here has
   another name only so the two can sit side by side. RRR.EXE 0x22ec9-0x23227, 0x35e bytes, the size
   of Kleurboek's and Stedentocht's SOUNDLIB fileio.c, whose debug info names the six functions in this
   order: init_snd_fileio_, snd_src_fseek_, snd_src_filelength_, snd_src_fopen_, snd_src_fclose_,
   exit_snd_fileio_ (research/discoveries.md "Sibling Davilex titles"). snd_src_fclose 0x231bf was
   first written as WINLIB's xvga_src_fclose because its 24 bytes equal REKEN's copy of that one; it
   is this module's (REKEN's own snd_src_fclose sits in dma6.c's call slot, rrr_names.txt).
   The same code as WINLIB's with three differences the bytes show: no "no copy" message and an `int`
   whence in snd_src_fseek, every seek on the caller's FILE, and "rb+" for the files opened from disk. */
#include <stdio.h>
#include <string.h>
#include <io.h>

/* The module's globals. The original names are the same as WINLIB fileio.c's (`_fileopened`,
   `_file_begin_pos`, `_file_end_pos`, `_files`: statics of each module) plus `_snd_res_fp` and
   `_snd_data_fp`, in that order (RKLEUR/topo debug info); the C names here carry a snd_ prefix so the
   names file can tell the two modules' apart. RRR: the word at 0x60070 and the run at 0x7fca4, in the
   same roles as WINLIB's (CONFIRMED by use). */
extern short snd_fileopened;        /* 0x60070 */
extern long  snd_file_begin_pos;    /* 0x7fca4 */
extern long  snd_file_end_pos;      /* 0x7fca8 */
extern FILE *snd_res_fp;            /* 0x7fcac */
extern FILE *snd_data_fp;           /* 0x7fcb0 */
extern short snd_files;             /* 0x7fcb4 */

extern void rc_error(char *fmt, ...);         /* 0x1be78, WINLIB rctools.c */
extern void debugmsg(const char *fmt, ...);   /* 0x1f063, WINLIB rctools.c */

/* 0x22ec9. */
int init_snd_fileio(char *res, char *data)
{
    if (snd_fileopened) {
        rc_error("%s(%d) : resource files already opened", "fileio.c", 18);
        return 1000;
    }
    if ((snd_res_fp = fopen(res, "rb")) == NULL) {
        rc_error("%s(%d) : could not open <%s>", "fileio.c", 25, res);
        return 1000;
    }
    snd_fileopened++;
    fread(&snd_files, 2, 1, snd_res_fp);
    if ((snd_data_fp = fopen(data, "rb")) == NULL) {
        rc_error("%s(%d) : could not open <%s>", "fileio.c", 33, data);
        return 1000;
    }
    snd_fileopened++;
    return 0;
}

/* 0x22f6c. */
int snd_src_fseek(FILE *fp, long offset, int whence)
{
    long pos;

    if (fp->_handle != snd_data_fp->_handle)
        return fseek(fp, offset, whence);
    pos = snd_file_begin_pos + offset;
    switch (whence) {
    case SEEK_CUR:
        return fseek(fp, pos, SEEK_SET);
    case SEEK_SET:
        if (pos > snd_file_end_pos || pos < snd_file_begin_pos) {
            rc_error("%s(%d) : fseeking past end or begin of file!", "fileio.c", 64);
            return 1001;
        }
        return fseek(fp, pos, SEEK_SET);
    case SEEK_END:
        return fseek(fp, offset + snd_file_end_pos, SEEK_SET);
    }
    return 0;
}

/* 0x22fea. */
long snd_src_filelength(FILE *fp)
{
    if (!snd_fileopened)
        rc_error("%s(%d) : attempt at reading unopened file length", "fileio.c", 83);
    if (fp->_handle == snd_data_fp->_handle)
        return snd_file_end_pos - snd_file_begin_pos;
    return filelength(fp->_handle);
}

/* 0x23031. */
FILE *snd_src_fopen(char *name)
{
    char entry[20];
    short i;
    FILE *f;

    if (!snd_fileopened) {
        if ((f = fopen(name, "rb+")) == NULL) {
            debugmsg(" %s(%d)  : file open failed [%s]\n", "fileio.c", 107, name);
            return NULL;
        }
        debugmsg(" %s(%d)  : file open succeeded [%s]\n", "fileio.c", 110, name);
        return f;
    }
    rewind(snd_res_fp);
    fread(&snd_files, 2, 1, snd_res_fp);
    for (i = 0; i < snd_files; i++) {
        fread(entry, 20, 1, snd_res_fp);
        fread(&snd_file_begin_pos, 1, 4, snd_res_fp);
        if (stricmp(entry, name) == 0) {
            if (i < snd_files - 1) {
                fread(entry, 20, 1, snd_res_fp);
                fread(&snd_file_end_pos, 1, 4, snd_res_fp);
            } else
                snd_file_end_pos = filelength(snd_data_fp->_handle);
            break;
        }
    }
    if (i == snd_files) {
        if ((f = fopen(name, "rb+")) == NULL) {
            debugmsg(" %s(%d)  : file open failed [%s]\n", "fileio.c", 136, name);
            return NULL;
        }
        debugmsg(" %s(%d)  : file open succeeded [%s]\n", "fileio.c", 139, name);
        return f;
    }
    fseek(snd_data_fp, snd_file_begin_pos, SEEK_SET);
    return snd_data_fp;
}

/* 0x231bf. 24 bytes, MATCH since 2026-11-30 (then under the name xvga_src_fclose). */
void snd_src_fclose(FILE *fp)
{
    if (fp->_handle != snd_data_fp->_handle)
        fclose(fp);
}

/* 0x231d7. */
void exit_snd_fileio(void)
{
    if (snd_fileopened > 0)
        fclose(snd_res_fp);
    else
        rc_error("%s(%d) : closing unopened file?");
    if (snd_fileopened > 1)
        fclose(snd_data_fp);
    else
        rc_error("%s(%d) : closing unopened file?");
    snd_fileopened = 0;
}
