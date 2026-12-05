/* audio.c - Davilex SOUNDLIB (C:\PROTMOD\SOUNDLIB\wc32\mod\audio.c): the resampler - it keeps the
   per-channel sample step and writes samples into the output buffer for the sound card module
   (dma6.c). rrr_libmap.tsv's `soundlib` rows for this module in RRR.EXE (all byte-equal REKEN's
   copy, evidence reken): create_step_table 0x2a247-0x2a281, mod_init_tables 0x2a281-0x2a28c,
   readjust_pitch 0x2a28c-0x2a2ad, mod_set_track_onoff 0x2a2b8-0x2a2e4, mod_toggle_track_onoff
   0x2a2e4-0x2a331, mod_resample 0x2a331-0x2a562, mod_resample_silence 0x2a562-0x2a5d4, reset_note
   0x2a5d4-0x2a5fb, set_current_pitch 0x2a5fb-0x2a609, set_current_volume 0x2a609-0x2a621,
   setup_audio 0x2a621-0x2a6a2, close_audio 0x2a6a2-0x2a6c0.
   In this file: all twelve, in address order (11 MATCH; mod_init_tables 1 byte, see its note), and
   mod_reset_ouput_buffer 0x2a2ad (REKEN's debug info has it at 1:0x16d93 in that gap; the libmap row
   is `unknown` only because RRR's store address differs from REKEN's).
   REKEN writes every function name with a trailing `_`: Watcom register calls, arguments in EAX,
   EDX, EBX, ECX (MATCHING.md section 2), result in EAX.
   The module's globals, REKEN's names (wdbg.py globals for REKEN.EXE): _step_table 2:0x27d4c,
   _max_buffer_size 2:0x2b524, _buffer 2:0x2b528, _sample_freq 2:0x2b52c, _opened 2:0x07310,
   _mod_stereo 2:0x07312, _output_buffer_ptr 2:0x07314, _mod_track_allowedp 2:0x07318. The RRR
   addresses come from the bytes: REKEN's copy of create_step_table (disasm.py reken 0x26d2d) zeroes
   0x67d4c, which wdbg names _step_table, where RRR's copy (0x2a247) zeroes 0x80d10, and REKEN's
   mod_reset_ouput_buffer_ (0x26d93) zeroes 0x47314 = _output_buffer_ptr where RRR's (0x2a2ad)
   zeroes 0x60444 - that fixes the 2:0x07310-0x07318 run on RRR's 0x60440 (opened/mod_stereo are
   already mapped there in src/lib/tracker.c), so _mod_track_allowedp = 0x60448 (STRONGLY
   SUPPORTED). step_table's length 3574 is REKEN's adjacency: _step_table 2:0x27d4c and
   _max_buffer_size 2:0x2b524 differ by exactly 0x37d8 = 3574 dwords, and create_step_table writes
   exactly 3574 entries (0x2a274 `cmp ebx,0x37d8`). */

#include <stdlib.h>

/* The instrument record, as audio.c sees it: its size 0x31 is player.c's stride (0x2b55e
   `imul edx,edx,0x31`) and the four fields here are fixed by mod_resample's displacements:
   0x2a37c `cmp esi,[edx+0x1d]` (the sample end, against the channel position), 0x2a435
   `cmp esi,[edx+0x21]` (the loop length, subtracted repeatedly), 0x2a3b1 `mov edx,[edx+0x29]`
   then `movsx edx,byte [edx+...]` (the sample data, signed bytes) and 0x2a41e
   `cmp dword [edx+0x2d],0` (the loop flag). Field names other than those are ours. */
typedef struct instrument {
    unsigned char pad[0x1d];        /* Watcom packs to 1 byte: 0x1d is unaligned */
    unsigned f1d;                   /* 0x1d sample end, in the same 8.8 scale as channel_s.pos */
    unsigned f21;                   /* 0x21 loop length, subtracted while pos >= it */
    int f25;                        /* 0x25, not touched here */
    signed char *data;              /* 0x29 the sample, signed 8-bit */
    int f2d;                        /* 0x2d nonzero = play (loop), zero = the note has finished */
} instrument;                       /* 0x31 */

/* The channel record, as audio.c sees it: the stride is player.c's 0x5c (0x2a299 `add eax,0x5c`,
   0x2a276 `lea ebx,[eax+0x170]` = 4 records). The fields are fixed by the offsets: pos 0x08 and
   state 0x04 (mod_resample 0x2a359 `mov edx,[ebx+4]`, 0x2a35e `cmp edx,1`, 0x2a377 `mov esi,[ebx+8]`
   with 0x2a37a `mov edx,[ebx]` then `cmp esi,[edx+0x1d]`),
   step 0x0c (0x2a4b6 `mov edx,[eax+0xc]; add [eax+8],edx`), volume 0x14 (0x2a3bb `imul edx,
   [eax+0x14]`, written by set_current_volume 0x2a60f/0x2a61d), 0x18 and 0x20 (reset_note 0x2a5ee
   `mov [eax+0x18],ebx` and 0x2a5f1 `mov [eax+0x20],ecx`), pitch 0x1c (set_current_pitch 0x2a5fb
   `mov [eax+0x1c],edx` then `mov [eax+0xc],edx`) and 0x34 (reset_note 0x2a5e7).
   The comparisons on 0x08 are unsigned (0x2a37f `jae`, 0x2a438 `jb`, and 0x2a39b `shr edx,8` for the
   sample index), so pos, f1d and f21 are unsigned. player.c names some of these offsets differently
   (its own view of the same record); field names other than the offsets are ours. */
typedef struct channel_s {
    instrument *ins;                /* 0x00 current instrument record */
    unsigned state;                 /* 0x04 switch in mod_resample: 1 = playing, 2 = past the end
                                       (unsigned: the switch tests it with jb/jbe, 0x2a361/0x2a367) */
    unsigned pos;                   /* 0x08 position in the sample, 8.8 */
    int step;                       /* 0x0c = step_table[pitch], the sample step */
    int pad10;                      /* 0x10 */
    int volume;                     /* 0x14, clamped 0..0x3f by set_current_volume */
    int f18;                        /* 0x18 reset_note's third parameter (also its pitch argument) */
    int pitch;                      /* 0x1c index into step_table */
    int f20;                        /* 0x20 reset_note's second parameter */
    int pad24[4];                   /* 0x24-0x33 */
    int f34;                        /* 0x34 zeroed by reset_note */
    int pad38[9];                   /* 0x38-0x58, not touched here */
} channel_s;                        /* 0x5c */

extern unsigned long step_table[3574];  /* 0x80d10, REKEN's _step_table (see the head comment) */
extern long mod_track_allowedp[5];      /* 0x60448, REKEN's _mod_track_allowedp */
extern short mod_stereo;                /* 0x60442, REKEN's audio.c _mod_stereo (word test 0x2a385) */
extern int output_buffer_ptr;           /* 0x60444, REKEN's _output_buffer_ptr: the write index, the
                                           global mod_reset_ouput_buffer 0x2a2ad zeroes */
extern int max_buffer_size;             /* 0x844e8, REKEN's _max_buffer_size: the overflow bound
                                           (0x2a53a `cmp eax,[0x844e8]`) */
extern unsigned char *out_buffer;       /* 0x844ec, REKEN's _buffer: the output buffer itself
                                           (0x2a4e5 `mov edx,[0x844ec]`, indexed by the write index) */
/* REKEN's _max_buffer_size 2:0x2b524 and _buffer 2:0x2b528 map to 0x844e8/0x844ec with exactly the
   offset its _step_table 2:0x27d4c maps to RRR's 0x80d10 (+0x58fc4), so the three are one run and
   their names carry over (CONFIRMED for step_table, STRONGLY SUPPORTED for the other two). */

extern short audio_opened;              /* 0x60440, REKEN's audio.c _opened */
extern int sample_freq;                 /* 0x844f0, REKEN's _sample_freq */

extern void rc_error(char *fmt, ...);   /* 0x1be78, WINLIB rctools.c: rc_error(fmt, file, line, ...) */
extern void debugmsg(const char *fmt, ...); /* 0x1f063, WINLIB rctools.c */
void set_current_pitch(channel_s *c, int pitch);
void close_audio(void);

/* CONFIRMED (2026-11-29): the division is unsigned (0x2a265 `xor edx,edx` + 0x2a267 `div ecx`, not
   `sar`/`idiv`), so the parameter and the table are unsigned; the dividend is the literal
   0x6d208001 loaded at 0x2a260 inside the loop (EAX dies in `div`). Two registers are
   strength-reduced: ECX = i*2*freq (preheader 0x2a25d `lea ecx,[eax+eax]`, step 0x2a26c `add
   ecx,esi` with ESI = 2*freq from 0x2a255) and EBX = 4*i (0x2a258 `mov ebx,4`, 0x2a269 `add ebx,4`
   before the store at 0x2a26e), and the loop test is `cmp ebx,0x37d8` = 4*3574 with `jne` back to
   0x2a260 and no entry test. REKEN's anchor for the store is its _step_table minus 4 (0x26d54 `mov
   [ebx+0x67d48],eax`, _step_table = 0x67d4c), so with EBX already incremented the first store is
   element 1 and the last element 3573: the leading zero store survives, and REKEN's copy zeroes
   0x67d4c = _step_table[0] itself (0x26d31). What picks the bytes is the order of the divisor's
   factors (2026-11-29, .work/pi/create_step_table/v.py, 5 rows -> 0): `freq * 2 * i` lets WCC
   compute freq*2 once and copy it for the induction step (`lea ecx,[eax+eax]` + `mov esi,ecx`, one
   byte short), while `i * 2 * freq`, `2 * i * freq`, `i * freq * 2` and `freq * (2 * i)` all make
   WCC materialise the doubled frequency twice, the game's two `lea r,[eax+eax]` at 0x2a255 and
   0x2a25d. A local for freq*2, `freq + freq` or a hand-written induction variable do not (5 rows). */
void create_step_table(unsigned freq)
{
    int i;

    step_table[0] = 0;
    for (i = 1; i < 3574; i++)
        step_table[i] = 0x6d208001 / (i * 2 * freq);
}

/* EAX = freq, EDX = the channel array or 0. The tail `call create_step_table` (0x2a281) then
   `test edx,edx; je 0x2a2ac` (0x2a286) then `mov eax,edx` (0x2a28a) running straight into
   readjust_pitch at 0x2a28c is WCC's cross-function tail merge, like support.c's floadlow
   (GOTCHAS "Levers"): the two functions must be adjacent in the object, which address order gives. */
/* differs: 11 bytes, same size, and fndiff shows 0 instruction rows - the one byte WCC gets wrong
   is the `je` displacement at +8 (0x2a288 `je 0x2a2ac`): the game jumps *forward* over
   readjust_pitch's body to its `ret`, we jump *back* to create_step_table's `ret` (the same
   instruction sequence, so the code is right and only the displacement differs). 15 spellings
   (.work/pi/mod_init_tables v.py/v2.py) leave the byte untouched: `if (!c) return;`, `if (c != 0)`,
   a `readjust_pitch` prototype (K&R and full) before the definition, `int`/`long freq`, `void *c`
   and `long c` with a cast, an explicit `return;`, an `else return;`, and `int` as the return type.
   The fall-through tail merge itself is reproduced (the call at 0x2a281, `test edx,edx` at 0x2a286,
   `mov eax,edx` at 0x2a28a running into 0x2a28c). */
void mod_init_tables(unsigned freq, channel_s *c)
{
    create_step_table(freq);
    if (c)
        readjust_pitch(c);
}

/* CONFIRMED (2026-11-29, .work/pi/readjust_pitch/v.py, 5 rows -> 0): it is an index loop over the
   four records, not a pointer walk - WCC strength-reduces `c[i]` into the game's shape itself:
   `mov ebx,eax` (0x2a28e, dead behind the next lea) + `lea ebx,[eax+0x170]` (0x2a290, the end), then
   body, `add eax,0x5c` (0x2a299) and the bottom test `cmp eax,ebx; jne` (0x2a2a6) with no entry
   test. Writing it with an explicit `channel_s *end = c + 4;` and a while or a do-while keeps WCC's
   entry test and costs 3-5 rows; `while (c != end)` is 3. */
void readjust_pitch(channel_s *c)
{
    int i;

    for (i = 0; i < 4; i++)
        c[i].step = step_table[c[i].pitch];
}

/* 0x2a2ad (REKEN's debug info names it, with its typo, between readjust_pitch_ and
   mod_set_track_onoff_). */
void mod_reset_ouput_buffer(void)
{
    output_buffer_ptr = 0;
}

/* EAX = track number, EDX = on. The guard is two tests, `test eax,eax; jl` + `cmp eax,4; jle`
   (0x2a2bb-0x2a2c2), and rc_error gets 120 (0x2a2c7 `push 0x78`) and 4 (0x2a2c4 `push 4`) with the
   module's own file name; the store happens either way (0x2a2db `mov [ebx*4+0x60448],edx`), so it
   is outside the guard. */
void mod_set_track_onoff(int nr, int on)
{
    if (nr < 0 || nr > 4)
        rc_error(" %s(%d) : illegal mod track nr %d (0..%d)\n", "audio.c", 120, nr, 4);
    mod_track_allowedp[nr] = on;
}

/* The same guard as mod_set_track_onoff with line 129 (0x2a300 `push 0x81`), and it returns the new
   value: 0x2a30d `cmp dword [edx*4+0x60448],0; sete al; movzx eax,al` is the `!`, spilled to a stack
   slot (0x2a31b `mov [esp],eax`) and reloaded for the store (0x2a320 `mov edx,[esp]`) through the EDX
   copy of the parameter, then copied to EAX at 0x2a32a for the return (GOTCHAS "Levers": WCC does not
   touch EAX for a void function). The `push edx` at 0x2a2e4 saves that parameter copy across the
   rc_error call; the `sub esp,4` behind it is the temporary for the element store, not a source local:
   holding the value in an `int on;` instead costs 4 rows (it keeps it in a register, no slot, no
   reloads). Four spellings reach 0 rows - `arr[nr] = !arr[nr]; return arr[nr];` (kept here),
   `return arr[nr] = !arr[nr];`, `on = !arr[nr]; return arr[nr] = on;` and
   `arr[nr] = arr[nr] ? 0 : 1; return arr[nr];` (.work/pi/mod_toggle_track_onoff v.py/v2.py, 15
   variants, the rest 4-14 rows): what the bytes fix is the read-modify-write of the element with a
   re-read of it in the return; which of the four it was is SPECULATIVE. */
int mod_toggle_track_onoff(int nr)
{
    if (nr < 0 || nr > 4)
        rc_error(" %s(%d) : illegal mod track nr %d (0..%d)\n", "audio.c", 129, nr, 4);
    mod_track_allowedp[nr] = !mod_track_allowedp[nr];
    return mod_track_allowedp[nr];
}

/* mod_resample 0x2a331 MATCH (2026-11-29, .work/pi/mod_resample v.py-v3.py, 151 -> 38 -> 6 -> 0 rows).
   EAX = the four channel records, EDX = the number of output samples. What the bytes fixed:
   - `ch = &c[j];` at the top of the body, not a `ch++` induction or `c[j]` everywhere (151 / 98 rows):
     the game holds the record twice, EBX for the strength-reduced &c[j] and EAX = the copy (0x2a35c
     `mov eax,ebx`), which pushes `right` out of the registers into [esp+0x14].
   - the switch on an unsigned state (0x2a361 `jb`, 0x2a367 `jbe`), case 1 falling through into case 2.
   - mono adds the sample unscaled (0x2a3ea-0x2a406 has no `add edx,edx`), stereo adds it twice.
   - in case 1 only, the sample index is a local `k` set in each arm *before* the track test
     (0x2a398-0x2a3a2, 0x2a3c3, 0x2a3ea; `k`'s home is [esp+0x10]); case 2 tests first and uses a
     compiler temporary at [esp+8] (0x2a464). One `k` before `if (mod_stereo)` costs 29 rows.
   - `right = left = 0x8000;` (also `left = 0x8000; right = left;`): 0x2a348 `mov edi,0x8000` then
     0x2a355 `mov [esp+0x14],edi`; `left = right = 0x8000;` stores the immediate (6 rows).
   - the instrument record has a field at 0x25 (data 0x29, loop flag 0x2d, end 0x31). */
#define ACCUM \
    if (mod_stereo) { \
        if (j == 0 || j == 3) { \
            if (mod_track_allowedp[j]) \
                left += 2 * (ch->ins->data[ch->pos >> 8] * ch->volume); \
        } else { \
            if (mod_track_allowedp[j]) \
                right += 2 * (ch->ins->data[ch->pos >> 8] * ch->volume); \
        } \
    } else { \
        if (mod_track_allowedp[j]) \
            left += ch->ins->data[ch->pos >> 8] * ch->volume; \
    }

#define ACCUM1 \
    if (mod_stereo) { \
        if (j == 0 || j == 3) { \
            k = ch->pos >> 8; \
            if (mod_track_allowedp[j]) \
                left += 2 * (ch->ins->data[k] * ch->volume); \
        } else { \
            k = ch->pos >> 8; \
            if (mod_track_allowedp[j]) \
                right += 2 * (ch->ins->data[k] * ch->volume); \
        } \
    } else { \
        k = ch->pos >> 8; \
        if (mod_track_allowedp[j]) \
            left += ch->ins->data[k] * ch->volume; \
    }

void mod_resample(channel_s *c, int n)
{
    int i, j;
    unsigned left, right;
    unsigned k;
    channel_s *ch;

    for (i = 0; i < n; i++) {
        right = left = 0x8000;
        for (j = 0; j < 4; j++) {
            ch = &c[j];
            switch (ch->state) {
            case 1:
                if (ch->pos < ch->ins->f1d) {
                    ACCUM1
                    ch->pos += ch->step;
                    break;
                }
                ch->state = 2;
                ch->pos -= ch->ins->f1d;
            case 2:
                if (!ch->ins->f2d) {
                    ch->state = 0;
                    break;
                }
                while (ch->pos >= ch->ins->f21)
                    ch->pos -= ch->ins->f21;
                ACCUM
                ch->pos += ch->step;
                break;
            }
        }
        if (mod_stereo) {
            out_buffer[output_buffer_ptr++] = left >> 8;
            out_buffer[output_buffer_ptr++] = right >> 8;
        } else
            out_buffer[output_buffer_ptr++] = left >> 8;
    }
    if (output_buffer_ptr > max_buffer_size)
        rc_error(" %s(%d) : output buffer overflow\n", "audio.c", 218);
}

/* MATCH (2026-11-29, .work/pi/mod_resample_silence/v.py): the stereo arm writes both bytes and the
   mono arm one, the same if/else as mod_resample's tail. `if (mod_stereo) <one>; <one>;` does the same
   thing but schedules the `inc edx` (i++) before the last store (2 rows). Line 240 (0x2a5b8). */
void mod_resample_silence(int n)
{
    int i;

    for (i = 0; i < n; i++) {
        if (mod_stereo) {
            out_buffer[output_buffer_ptr++] = 0x80;
            out_buffer[output_buffer_ptr++] = 0x80;
        } else
            out_buffer[output_buffer_ptr++] = 0x80;
    }
    if (output_buffer_ptr > max_buffer_size)
        rc_error(" %s(%d) : output buffer overflow\n", "audio.c", 240);
}

void reset_note(channel_s *c, int v, int p)
{
    c->pos = 0;
    c->state = 1;
    c->f34 = 0;
    c->f18 = p;
    c->f20 = v;
    set_current_pitch(c, p);
}

void set_current_pitch(channel_s *c, int pitch)
{
    c->pitch = pitch;
    c->step = step_table[pitch];
}

/* MATCH (2026-11-29, .work/pi/set_current_volume/v.py): clamp the parameter, then one store; WCC
   splits the store into the v < 0 arm itself (0x2a60d `xor edx,edx; mov [eax+0x14],edx; ret`).
   Storing in each arm instead gives `mov [eax+0x14],imm` (6 rows), `> 0x3f` 2 rows. */
void set_current_volume(channel_s *c, int v)
{
    if (v < 0)
        v = 0;
    else if (v >= 0x40)
        v = 0x3f;
    c->volume = v;
}

/* setup_audio, close_audio, reset_note, set_current_pitch: MATCH on the first draft (2026-11-29). */
int setup_audio(int freq)
{
    max_buffer_size = (mod_stereo + 1) * freq * 4;
    if (audio_opened)
        close_audio();
    debugmsg(" mod size : %d\n", max_buffer_size);
    sample_freq = freq;
    out_buffer = malloc((mod_stereo + 1) * freq * 4);
    if (!out_buffer)
        rc_error(" %s(%d) : Insufficient memory", "audio.c", 298);
    audio_opened = 1;
    return sample_freq;
}

void close_audio(void)
{
    if (audio_opened)
        free(out_buffer);
    audio_opened = 0;
}
