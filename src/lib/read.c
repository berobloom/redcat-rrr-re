/* read.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\read.c): reading a MOD song file into a
   song block. rrr_libmap.tsv's `soundlib` rows for this module in RRR.EXE (all byte-equal REKEN's
   copy, evidence reken): checkgetc 0x3b988-0x3b9a3, getstring 0x3b9a3-0x3b9c7, getushort
   0x3b9c7-0x3b9e7, lread 0x3b9e7-0x3b9ff, fill_sample_info 0x3b9ff-0x3bb2a, fill_song_info
   0x3bb2a-0x3bb90, fill_event 0x3bb90-0x3bc45, fill_pattern 0x3bc45-0x3bc8c, read_sample
   0x3bc8c-0x3bca7, new_song 0x3bca7-0x3bd28, release_song 0x3bd28-0x3bd69, check_signature
   0x3bd69-0x3be5c, mod_read_song 0x3be5c-0x3bfd1. All thirteen, in address order; no range of the
   module is missing.
   REKEN writes every function name with a trailing `_`: Watcom register calls, arguments in EAX,
   EDX, EBX, ECX (MATCHING.md section 2), result in EAX.
   The module has no data of its own: the only global it touches is `error` at 0x84ec8 (REKEN's
   tracker.c _error, 2:0x2be04), which it sets to 0 (mod_read_song 0x3be69), 1 (checkgetc 0x3b995),
   2 (fill_sample_info 0x3ba62, fill_song_info 0x3bb81), 3 (fill_sample_info 0x3baee, new_song
   0x3bcbe) and 8 (mod_read_song 0x3be7e), and tests after every fill/read step.
   The song block: mod_read_song mallocs it (new_song 0x3bcab `mov eax,0x6bf`) and tracker.c stores
   the result at 0x6c374 (src/lib/tracker.c). Its layout is fixed by the three walks over it:
   title 0x00-0x14 (getstring 0x3beb8 with EAX = the block, count 0x14, so 20 characters and a
   terminator), voice[32] at 0x15 with stride 0x31 (new_song's zero loop 0x3bcfb-0x3bd1e runs EAX
   0x31..0x620 in steps of 0x31 and its five stores are the record's 0x00, 0x17, 0x27, 0x29 and 0x2d;
   mod_read_song walks 0x46..0x604 in the same stride = voice[1..31], which is why the 15/31 sample
   loop starts at index 1), the song info at 0x635 = 0x15 + 32 * 0x31 (fill_song_info's base), and
   the pattern buffer pointer at 0x6bb = info + 0x86 (mod_read_song 0x3bf3a). Field names are ours
   except where the format is public knowledge (title, name, length, finetune, volume, period). */

#include <stdio.h>
#include <stdlib.h>

typedef struct instrument {
    char   name[23];          /* 0x00: getstring writes 0x16 characters and a terminator at 0x16 */
    unsigned short length;     /* 0x17 samples; fill_sample_info 0x3ba1b. CONFIRMED unsigned short:
                                  every load is movzx (0x3bae1, 0x3bb06), the halving is `shr word`
                                  (0x3ba9d) and the two empty tests are `jbe` (0x3badf, 0x3bb04),
                                  while volume/finetune compare with `jle` (0x3ba70, 0x3ba7d) */
    unsigned short loop_start; /* 0x19; 0x3ba3c */
    unsigned short loop_length;/* 0x1b; 0x3ba47 */
    unsigned length_8;        /* 0x1d = length << 8 (0x3bb12-0x3bb19), the scale audio.c compares */
    unsigned loop_length_8;   /* 0x21 = loop_length << 8 (0x3bb1c-0x3bb23) */
    short  volume;            /* 0x25, clamped to 0x40 (0x3ba7d) */
    short  finetune;          /* 0x27, set to 0 above 0xf (0x3ba70) */
    signed char *data;        /* 0x29 = malloc(length << 1) (0x3bae1), NULL = not loaded */
    signed char *loop_end;    /* 0x2d = data + loop_start (0x3bb06-0x3bb0f) */
} instrument;                 /* 0x31 (audio.c's stride, 0x2b55e `imul edx,edx,0x31`) */

typedef struct event {
    unsigned char instrument;   /* 0x00: bit 4 of the first byte, high nibble of the third */
    unsigned char sample;       /* 0x01: low nibble of the third */
    unsigned char param;        /* 0x02: the fourth byte */
    unsigned char note;         /* 0x03: find_note's index for the period */
    short         period;       /* 0x04 */
} event;                        /* 6 */

typedef struct song_info {
    short numpat;             /* 0x00: checkgetc, and fill_song_info rejects 0 (0x3bb7b) */
    short maxpat;             /* 0x02: start -1, raised to the largest pattern number read */
    short f4;                 /* 0x04, zeroed by new_song (0x3bce2), not read here */
    unsigned char number[128];/* 0x06: the pattern table, one byte per order position */
    struct event *pattern;    /* 0x86: the pattern buffer, malloc((maxpat * 3) << 9) = 0x600 per
                               pattern; the reader steps it 0x100 events per pattern */
} song_info;                  /* 0x8a; song + 0x635, REKEN's player.c _info */

typedef struct song {
    char        title[21];    /* 0x00 */
    instrument  voice[32];    /* 0x15, used 1..31 */
    song_info   info;         /* 0x635 */
} song;                       /* 0x6bf */

extern long error;            /* 0x84ec8, REKEN's tracker.c _error */
extern void debugmsg(const char *fmt, ...);   /* 0x1f063, WINLIB rctools.c */
extern void rc_error(const char *fmt, ...);   /* 0x1be78 */
extern int  find_note(int pitch);             /* 0x35460, notes.c */

/* One byte, with the error flag set on EOF (0x3b995 `mov dword [error],1`). The `push edx`/`pop edx`
   pair 0x3b988/0x3b9a1 with nothing else in the frame is WCC's one-slot frame (GOTCHAS). */
int checkgetc(FILE *f)
{
    int c;

    c = fgetc(f);
    if (c == EOF)
        error = 1;
    return c;
}

/* n bytes into s as characters, then a terminator (0x3b9bf `mov byte [edi+esi],0`). EBX counts and
   EDX walks the pointer, and the loop is bottom-tested with an entry jump. */
void getstring(FILE *f, char *s, int n)
{
    int i;

    for (i = 0; i < n; ) {
        s[i] = checkgetc(f);
        i++;
    }
    s[n] = 0;
}

/* A 16-bit big-endian word: the first byte is shifted before the second is read, and the second
   call's result is ORed with the first from its slot (0x3b9d2 `shl eax,8`, 0x3b9d5 `mov [esp],eax`,
   0x3b9df `or eax,[esp]`). */
int getushort(FILE *f)
{
    return (checkgetc(f) << 8) | checkgetc(f);
}

/* fread with the record count folded into the size: EAX = buffer, EDX = movzx BX (0x3b9e9),
   EBX = 1, ECX = stream (0x3b9f5-0x3b9f7). */
void lread(FILE *f, void *buf, unsigned short n)
{
    fread(buf, n, 1, f);
}

/* One sample description of a 4-channel MOD, then the sanity fixes the format needs. The name comes
   first (0x3ba0f, count 0x16 in EBX), then length (getushort 0x3ba16), finetune and volume
   (checkgetc 0x3ba21/0x3ba2c), loop start and loop length (0x3ba37/0x3ba42).
   CONFIRMED by the bytes: `length` is compared unsigned in the first test (0x3ba5a `cmp word
   [ecx+0x17],0x7fff; jbe` - the arm that sets error = 2 also returns, 0x3ba6c) and signed for the
   two clamps (0x3ba70/0x3ba7d `jle`), the loop tests re-read both fields each time (no holder), and
   the loop_length arm recomputes it as a 16-bit subtraction (0x3bac2-0x3bac9 `mov si,word; sub si,
   word; mov word`) after comparing unsigned (0x3baa1 `cmp word [ecx+0x1b],1; jne`, 0x3babe `jle`).
   The three `shl word` at 0x3bace-0x3bad6 double the three counts before the length is used as bytes,
   and 0x3bada `cmp word [ecx+0x17],0; jbe` skips the allocation for a zero length. */
void fill_sample_info(instrument *v, FILE *f)
{
    signed char *d;

    getstring(f, v->name, 0x16);
    v->length = getushort(f);
    v->finetune = checkgetc(f);
    v->volume = checkgetc(f);
    v->loop_start = getushort(f);
    v->loop_length = getushort(f);
    if (v->length == 1)
        v->length = 0;
    else if (v->length > 0x7fff) {
        error = 2;
        return;
    }
    if (v->finetune > 0xf)
        v->finetune = 0;
    if (v->volume > 0x40)
        v->volume = 0x40;
    if (v->loop_length + v->loop_start - 1 > v->length)
        v->loop_start >>= 1;
    if (v->loop_length == 1)
        v->loop_length = 0;
    else if (v->loop_length + v->loop_start > v->length)
        v->loop_length = v->length - v->loop_start;
    v->length <<= 1;
    v->loop_start <<= 1;
    v->loop_length <<= 1;
    if (v->length > 0) {
        d = malloc(v->length);
        if (!d) {
            error = 3;
            return;
        }
        v->data = d;
        if (v->loop_length > 0)
            v->loop_end = v->data + v->loop_start;
    }
    v->length_8 = v->length << 8;
    v->loop_length_8 = v->loop_length << 8;
}

/* The song info: pattern count, the order list and its highest number. EAX = info, EDX = stream.
   CONFIRMED: maxpat starts at -1 (0x3bb45 `mov word [ebx+2],0xffff`), the table loop walks a pointer
   EDX from info+1 to info+0x80 (the EDI bound, 0x3bb4b) storing at [edx+5], so 128 bytes at info+6,
   and it is entered by fall-through with its test at the bottom; the byte is compared with 0x80
   signed-after-clamp (0x3bb58 `cmp eax,0x80; jl`, `xor eax,eax` when it is not) and raised against
   the `movsx`ed word, so maxpat is `short`; 0x3bb75 `inc word [ebx+2]; je` then `cmp word [ebx],0;
   jne` is one `||` over the pre-increment. */
void fill_song_info(song_info *info, FILE *f)
{
    int c;
    int i;

    info->numpat = checkgetc(f);
    checkgetc(f);                  /* the byte after the count: read at 0x3bb3e, never used */
    info->maxpat = -1;
    for (i = 0; i < 0x80; ) {
        c = checkgetc(f);
        if (c >= 0x80)
            c = 0;
        if (c > info->maxpat)
            info->maxpat = c;
        info->number[i] = c;
        i++;
    }
    if (!++info->maxpat || !info->numpat)
        error = 2;
}

/* One 6-byte event. CONFIRMED (the four calls run EAX = stream each time and the results live in
   ECX, a slot, ESI and a slot): period = ((first & 0xf) << 8) | second (0x3bbdb `and al,0xf`,
   0x3bbe1 `shl eax,8`, 0x3bbe6 `or edx,eax`), the instrument byte keeps only bit 4 of the first byte
   and the high nibble of the third, shifted arithmetically (0x3bbd3 `and ecx,0x10`, 0x3bbd8 `sar
   esi,4`, 0x3bbe4 `or ecx,esi`, 0x3bbe8 `mov [ebx],cl`), the low nibble of the third goes to +1
   (0x3bbc3 `mov ah,[esp]`, 0x3bbc6 `and ah,0xf`) and the fourth byte to +2. find_note's argument is
   the `movsx`ed period (0x3bbea) and its byte result is stored at +3 (0x3bbf6); both messages read
   the period back from the field. */
void fill_event(event *ev, FILE *f)
{
    int a, b, c, d;

    a = checkgetc(f);
    b = checkgetc(f);
    c = checkgetc(f);
    d = checkgetc(f);
    ev->sample = c & 0xf;
    ev->param = d;
    ev->period = b | ((a & 0xf) << 8);
    ev->instrument = (c >> 4) | (a & 0x10);
    ev->note = find_note(ev->period);
    if (ev->period > 0xd60) {
#line 182 "read.c"
        debugmsg(" %s(%d) : error: pitch %d out of range\n", "read.c", __LINE__, ev->period);
    } else if (ev->period && ev->note == 0xfe) {
#line 185 "read.c"
        debugmsg(" %s(%d) : warning : no note for pitch %d\n", "read.c", __LINE__, ev->period);
    }
}

/* One pattern: 4 channels x 64 events of 6 bytes, the channels 0x180 apart. EAX = destination,
   EDX = stream. CONFIRMED: the outer counter EDI runs 0..0x3f with `imul ebx,edi,6` (0x3bc5b) and the
   inner walk adds 0x180 (0x3bc6b) against a destination end that also grows by 6 per round (0x3bc62
   `add esi,ebp`, 0x3bc7b `add ebp,6`), so the events of one row are dest+6i, dest+6i+0x180, ... */
void fill_pattern(event *dest, FILE *f)
{
    int row, ch;

    for (row = 0; row < 64; row++)
        for (ch = 0; ch < 4; ch++)
            fill_event(dest + ch * 64 + row, f);
}

/* The sample data, if the sample was allocated (0x3bc90 `cmp dword [eax+0x29],0; je`). */
void read_sample(instrument *v, FILE *f)
{
    if (v->data)
        lread(f, v->data, v->length);
}

/* The 0x6bf song block with every voice cleared. CONFIRMED: five head stores then 32 records (EDX =
   block + 0x620 is the walk bound, 0x3bceb), and the game clears name[0], length, finetune, data and
   loop_end - not the whole record. */
song *new_song(void)
{
    song *s;
    int i;

    s = malloc(sizeof(song));
    if (!s) {
        error = 3;
        return s;
    }
    s->title[0] = 0;
    s->info.numpat = 0;
    s->info.maxpat = -1;
    s->info.f4 = 0;
    s->info.pattern = 0;
    for (i = 0; i < 32; i++) {
        s->voice[i].finetune = 0;
        s->voice[i].name[0] = 0;
        s->voice[i].length = 0;
        s->voice[i].data = 0;
        s->voice[i].loop_end = 0;
    }
    return s;
}

/* Free every sample, the pattern buffer and the block (0x3bd35 walks the 32 records, tests [edx+0x3e]
   = data, and 0x3bd4a/0x3bd5e free info.pattern then the block). */
void release_song(song *s)
{
    int i;

    for (i = 0; i < 32; i++)
        if (s->voice[i].data)
            free(s->voice[i].data);
    if (s->info.pattern)
        free(s->info.pattern);
    free(s);
}

/* The tag at file offset 0x438 (= 1080, the tag field of a 1084-byte MOD header). CONFIRMED: seek to
   0x438 from the start, four fgetc, seek back to 0 (0x3bd71 `mov edx,0x438`, 0x3bdd3 `mov eax,ecx` +
   0x3bdc9 `xor edx,edx`; the library calls take EAX = stream, EDX = offset, EBX = whence), and four
   straight-line compare chains - no loop, no signature table. The tags are the MOD family: "M.K.",
   "M&K!", "M!K!" and "FLT4" (0x3bdda-0x3be51). It returns a SHORT: the caller tests AX, not EAX
   (mod_read_song 0x3be97 `test ax,ax`), so a known tag means 31 voices and an unknown one 15.
   The four locals are `char`, not `int`: every fgetc result is stored as a dword and read back as a
   byte (0x3bd8c `mov [esp+4],eax`, 0x3bd90 `mov al,[esp+4]`, 0x3bd94 `mov [esp+0x10],al`), which is
   what WCC386 emits when an int expression is assigned to a char lvalue - the dword slot is the
   temporary, the byte slot is the variable. Writing them as `int` and re-testing the values costs 59
   rows. The frame is 0x20 = four temporaries plus four char slots. */
short check_signature(FILE *f)
{
    char a, b, c, d;

    if (fseek(f, 0x438, 0))
        return 0;
    a = fgetc(f);
    b = fgetc(f);
    c = fgetc(f);
    d = fgetc(f);
    fseek(f, 0, 0);
    if (a == 'M' && b == '.' && c == 'K' && d == '.')
        return 1;
    if (a == 'M' && b == '&' && c == 'K' && d == '!')
        return 1;
    if (a == 'M' && b == '!' && c == 'K' && d == '!')
        return 1;
    if (a == 'F' && b == 'L' && c == 'T' && d == '4')
        return 1;
    return 0;
}

/* The whole file. EAX = name, EDX = mode (BX is tested, 0x3be8d `test bx,bx`), result in EAX: the
   song, or 0 with `error` set. CONFIRMED: error is cleared at 0x3be69 before fopen; 15 voices when
   mode is set and the signature check fails, 31 otherwise (0x3be8d-0x3bea3); the title is read into
   the block's start with count 0x14; every fill step is followed by `cmp dword [error],0; jne`
   (0x3bec4, 0x3bee6, 0x3bf08, 0x3bf60, 0x3bf87); the 4-byte skip at 0x3bf1f only runs for 31 voices;
   the pattern buffer is maxpat * 3 * 0x200 bytes (0x3bf2d `shl eax,2`, 0x3bf30 `sub eax,ebx`, 0x3bf32
   `shl eax,9`) with maxpat `movsx`ed from info+2; the pattern loop counts patterns in EBX and steps an
   EVENT POINTER (0x3bf62 `add edi,0x600` = 0x100 * 6), so `info.pattern` is an `event *` and one
   pattern is 256 events. The error path closes the file, releases the song and calls rc_error with the
   name (0x3bfc4 `push dword [esp+0x34]`, the parameter saved at 0x3be61 `push eax`); 0x3bfce pushes the
   block but EAX is reloaded from [esp+0x30] by the call at 0x3bfd1, so the block argument is dead code
   in the game. */
song *mod_read_song(char *name, short mode)
{
    FILE *f;
    song *s;
    int nsamp, i, j;
    int off;
    instrument *v;

    error = 0;
    if (!(f = fopen(name, "rb"))) {
        error = 8;
        return 0;
    }
    if (!mode || check_signature(f))
        nsamp = 0x1f;
    else
        nsamp = 0xf;
    s = new_song();
    getstring(f, s->title, 0x14);
    if (error)
        goto bad;
    for (i = 1, v = &s->voice[1]; i <= nsamp; v++, i++) {
        fill_sample_info(v, f);
        if (error)
            goto bad;
    }
    fill_song_info(&s->info, f);
    if (error)
        goto bad;
    if (nsamp == 0x1f)
        fseek(f, 4, 1);
    s->info.pattern = malloc(((int)s->info.maxpat * 3) << 9);
    if (!s->info.pattern)
        goto bad;
    off = 0;
    for (j = 0; j < s->info.maxpat; ) {
        fill_pattern(s->info.pattern + off, f);
        if (error)
            goto bad;
        off += 0x100;
        j++;
    }
    v = &s->voice[1];
    for (i = 1; i <= nsamp; ) {
        read_sample(v, f);
        if (error)
            goto bad;
        v++;
        i++;
    }
    fclose(f);
    return s;
bad:
    fclose(f);
    release_song(s);
#line 364 "read.c"
    rc_error(" %s(%d) : errors while reading song %s\n", "read.c", __LINE__, name);
    return 0;
}
