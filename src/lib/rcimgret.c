/* rcimgret.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\rcimgret.c): the RC images held in memory
   while a set of animations runs. Four `winlib` rows in rrr_libmap.tsv, 0x2631f-0x2643f in RRR.EXE,
   the same bytes as REKEN's copy; names from REKEN's debug info (it writes register calls with WCC's
   trailing `_`, so the C names have none). All four are register calls (-3r), so their parameters
   come in EAX, EDX, EBX, ECX (MATCHING.md section 2).
   Not in this file: 0x2643f-0x2698a, the row rrr_libmap.tsv calls `davilex-diff` (evidence: strings)
   - RRR's copy continues with load_mem_images 0x2643f and disable_mem_images 0x2670e, whose bytes are
   not REKEN's (REKEN names seven rcimgret.c functions: alloc_mem_images_, free_mem_images_,
   mc_compare_, scan_ahead_, use_mem_images_, disable_mem_images_, init_mem_images_). A rel32 `call`
   scan of the code object finds one caller here, alloc_mem_images from 0x26820 (inside that
   davilex-diff region); free_mem_images, mc_compare and scan_ahead have no caller in RRR.EXE - they
   are linked in with the object. */
#include <stdlib.h>

/* The 12-byte record: these four functions only ever touch its first dword (0x26328/0x26354 size the
   entries at 0xc; that dword is zeroed by alloc, freed by free, so it is a pointer). The rest of the
   shape is src/rrr.h's `struct frame`, which reads +4/+6 as shorts. SPECULATIVE beyond +0. */
typedef struct {
    void  *img;         /* +0 */
    short  w, h;        /* +4, +6 */
    short  f8, fa;      /* +8, +0xa */
} frame;

/* REKEN's names for the module's four globals (wdbg.py REKEN.EXE globals: `_xvga_mem_images`,
   `_max_mem_image_ptr`, `_mem_image_usage`, `_alloc_mem_images_ok`). STRONGLY SUPPORTED mapping onto
   RRR's addresses: REKEN's rcimgret.c data run is 2:0x6fdc, 0xc bytes, holding the four at 0x6fdc,
   0x6fe0, 0x6fe2, 0x6fe6 - dword, word, dword, word - and RRR's code touches exactly 0x600d0 (dword),
   0x600d4 (word), 0x600d6 and 0x600da (word), the same sizes in the same order. src/rrr.h names the
   first three frames, anim_err and anim_bytes. */
extern frame *xvga_mem_images;      /* 0x600d0 */
extern short  max_mem_image_ptr;    /* 0x600d4 */
extern long   mem_image_usage;      /* 0x600d6 */
extern short  alloc_mem_images_ok;  /* 0x600da */

extern void rc_error(char *fmt, ...);   /* 0x1be78, WINLIB rctools.c: rc_error(fmt, file, line, ...) */

/* EAX = the number of records to set up. The count is stored in the global before malloc runs
   (0x26321) and the zeroing loop reads it back from there every round (0x26365 `cmp ax, word
   [0x600d4]`), and the malloc result is stored before it is tested (0x26330 `mov [0x600d0],eax;
   test eax,eax`). The loop counter is 16-bit: `cmp ax,...` and 0x26351 `movsx edx,ax`. The line
   number 32 is the game's, 0x26339 `push 0x20`. Return type SPECULATIVE (nothing here shows it). */
short alloc_mem_images(short n)
{
    short i;

    max_mem_image_ptr = n;
    xvga_mem_images = malloc(n * 12);
    if (!xvga_mem_images)
        rc_error("%s(%d) :\n\t\tnot enough memory free for image allocation.\n", "rcimgret.c", 32);
    for (i = 0; i < max_mem_image_ptr; i++)
        xvga_mem_images[i].img = 0;
    alloc_mem_images_ok = 1;
    return 0;
}

/* Every record's image buffer is freed if it has one, then the record array itself. The loop counter
   is 16-bit again (0x263a0 `cmp dx, word [0x600d4]`), and the count is left at -1 for the next
   alloc (0x263b9 `mov word [0x600d4],0xffff`). */
short free_mem_images(void)
{
    short i;

    for (i = 0; i < max_mem_image_ptr; i++)
        if (xvga_mem_images[i].img)
            free(xvga_mem_images[i].img);
    if (xvga_mem_images)
        free(xvga_mem_images);
    max_mem_image_ptr = -1;
    xvga_mem_images = 0;
    return 0;
}

/* EAX and EDX point at two image numbers: the usual -1/0/1 ordering comparison, a dword signed
   compare (0x263d4 `cmp ebx,[edx]` with 0x263d2 `mov ebx,[eax]`), -1, 1 or 0 in EAX. */
short mc_compare(long *a, long *b)
{
    if (*a < *b)
        return -1;
    else if (*a > *b)
        return 1;
    return 0;
}

/* EAX = a -1-terminated list of image numbers, EDX = where to start. Walks forward while the numbers
   run consecutively (*p is the old one plus 1, or there is no old one yet: -255 in ECX, 0x263f3),
   complains about anything at or past the count, and returns the last position reached (0x26439 `lea
   eax,[ebx-1]`). The count is re-read from the global inside the loop (0x263fc `movsx eax, word
   [0x600d4]`), and the line number 93 is the game's, 0x2640b `push 0x5d`. The three int arguments go
   on in the order *p, max_mem_image_ptr, i (0x26407-0x26409 `push ebx; push eax; push [edx]`), which
   reads as a mix-up against the message's own wording - the game's, copied. */
short scan_ahead(int *list, int n)
{
    int i = n;
    int r;
    int *p = list + n;
    int prev = -255;

    /* the empty init and increment are the game's shape: a `while` keeps the test inline at the top
       (5 rows) where the `for` gives 0x263fa `jmp test` and the cmp/jge at 0x26434 (2 rows) */
    for ( ; *p >= 0; ) {
        if (*p >= max_mem_image_ptr)
            rc_error("%s(%d) : out of array bounds %d (max:%d), array item :%d",
                     "rcimgret.c", 93, *p, max_mem_image_ptr, i);
        if (prev == *p - 1 || prev == -255) {
            i++;
            prev = *p;
            p++;
        } else
            break;
    }
    /* the game computes the return value into a local first, and that is what gives its `lea
       eax,[ebx-1]` at 0x26439: `return i - 1;` (and `i--`, `--i`, `i -= 1`) all come out as
       `mov eax,ebx; dec eax` (2 rows; .work/pi/scan_ahead/v2.py, 12 variants) */
    r = i - 1;
    return r;
}
