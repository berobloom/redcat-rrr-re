/* Davilex SOUNDLIB module `C:\PROTMOD\SOUNDLIB\wc32\mod\commands.c` (REKEN's debug info names all
   24 functions and the range; reverse-engineering/analysis/rrr_libmap.tsv rows 0x34ef3-0x353f0,
   1,277 bytes). In RRR: do_slide 0x34ef3, set_upslide 0x34f04, set_downslide 0x34f1e, do_vibrato
   0x34f3b, set_vibrato 0x34f73, do_arpeggio 0x34f9e, set_arpeggio 0x34fbb, do_slidevol 0x350b2,
   set_slidevol 0x350c3, do_retrig 0x350e4, do_latestart 0x35107, do_cut 0x3512b (its REKEN range runs
   to 0x35182 and holds set_extended's 16-entry switch table 0x35142-0x35181), set_extended 0x35182,
   do_portamento 0x352ce, set_portamento 0x35309, do_portaslide 0x35337, set_portaslide 0x35348,
   do_vibratoslide 0x3536b, set_vibratoslide 0x35375, set_speed 0x35382, set_skip 0x35396,
   set_fastskip 0x353bd, set_offset 0x353d1, set_volume 0x353de-0x353f0. All 24, in address order,
   with REKEN's other two commands.c functions: do_nothing 0x34ef2 (before them) and mod_init_effects
   0x353f0 (after), which fills the table these names go into.

   CONFIRMED: the two calling shapes. The `set_` functions take the automaton and the channel
   (EAX = automaton, EDX = channel) - the same shape as player.c's `eval[16]` table, which
   mod_init_effects 0x353f0-0x3545f fills with exactly these addresses in effect-number order (index
   0 set_arpeggio, 1 set_downslide, 2 set_upslide, 3 set_portamento, 4 set_vibrato, 5 set_portaslide,
   6 set_vibratoslide, 7 and 8 do_nothing, 9 set_offset, 10 set_slidevol, 11 set_fastskip, 12
   set_volume, 13 set_skip, 14 set_extended, 15 set_speed). The `do_` functions take one argument
   (EAX = channel): they are what the `set_` functions install at channel+0x58, which player.c ticks.
   CONFIRMED: the table is 16 dwords at 0x6885c-0x6889c (stride 4, nothing between them), indexed by
   the MOD effect number. player.c reaches it at 0x2b64c (`lea edx,[eax-1]; cmp edx,0xf; ja` then
   `shl eax,2; call dword ptr cs:[eval + eax]`). Effects 7 and 8 are NOT in commands.c: their handlers
   are 0x35829 and 0x3578b, in the automato.c part of the module.
   CONFIRMED: the effect argument is automaton+0xb5 (REKEN/player.c's `fb5`), read as `(fb5 >> 4)` and
   `(fb5 & 0xf)` nibbles by the commands that need two of them, and the parameter is skipped entirely
   when fb5 is 0 - `cmp dword [eax+0xb5],0; je` at 0x34f0b, 0x34f25, 0x34f7b, 0x34fc2, 0x35311,
   0x35350: a MOD effect with no argument repeats the previous one. fb5 is one packed byte: for
   set_extended the upper nibble is the sub-effect (`sar edx,4` feeds the switch) and the lower nibble
   is the parameter (`and edx,0xf` at 0x351a3, 0x351e2, 0x35249, 0x35261, 0x3526f, 0x35281, 0x3529a,
   0x352ae); set_arpeggio uses both nibbles as semitone offsets (0x34fe1/0x35017) and set_skip decodes
   them as a decimal pair (`sar edx,4; imul edx,edx,0xa; and eax,0xf; add edx,eax` at 0x3539e).
   CONFIRMED: set_extended (0x35182) is a switch on fb5 >> 4: `sar edx,4` + `cmp edx,0xf` + `ja` +
   `jmp dword ptr cs:[edx*4+0x35142]` (0x3518d-0x35199) with the 16 table words listed above; eleven
   of the sixteen entries are 0x352cc, the empty default.
   CONFIRMED: the pitch the effects move is channel+0x18 (a period: clamped to 0x1c..0xd60 at
   0x351ad-0x351d7, the same 0xd60/0x1c pair find_note bounds at 0x35467/0x3546c), and it is pushed
   into audio.c with set_current_pitch (0x2a5fb, EAX = channel, EDX = period) - so the `pitch` field
   audio.c sees at channel+0x1c is a copy of it made by set_current_pitch, not the value the effects
   edit. Volumes work the same way on channel+0x14 through set_current_volume (0x2a609).
   CONFIRMED: the vibrato table is 64 dwords at 0x6a3f4 (0x34f4c `mov edx,[edx*4+0x6a3f4]` after
   `and [ebx+0x34],0x3f`) and the arpeggio looks notes up in notes.c's pitch_table (0x6a4f8) with a
   row stride of 0x150 = 84 * 4 (0x35044 `imul eax,[edx+0x10],0x150`), so channel+0x10 is a
   pitch_table row, exactly as player.c has it, and channel+0x20 is the note number (0xfe = no note,
   the value fill_event writes, and 0x54 = 84 the row length, both at 0x34fcf/0x35000/0x35028).
   CONFIRMED: all 14 eval-table handlers have the same prototype, (automaton *, channel *), even where
   the channel is unused. set_speed (0x35382), set_skip (0x35396) and set_fastskip (0x353bd) start
   straight with `mov edx,[eax+0xb5]`; WCC only omits the scratch `push edx` there when a second
   register argument already occupies EDX.
   CONFIRMED: notes.c's pitch_table is addressed as (pitch_table + row * 84)[note]: 0x35044 `imul eax,
   dword ptr [edx + 0x10], 0x150` (= 84 * 4 bytes), then the note offset is added, then `mov eax, dword
   ptr [eax + 0x6a4f8]`; again at 0x35055, 0x35073 and 0x35087. Writing it as one index,
   pitch_table[row * 84 + note], makes WCC scale the index instead (`mov eax,[eax*4+0x6a4f8]`) and does
   not match: the row pointer has to be formed before the note is added. 84 = the row length.
   CONFIRMED: set_extended's two pitch clamps (case 0 at 0x351ad, case 2 at 0x351d4) are conditional
   assignments, not ifs: `cmp [eax+0x18],0xd60; jge 0x351cb (mov edx,0xd60); mov [eax+0x18],edx;
   cmp edx,0x1c; jle ...; mov edx,[eax+0x18]` - the pitch is re-read and stored back once per test, so
   `c->pitch = c->pitch < 0xd60 ? c->pitch : 0xd60;` reproduces it and `if (>=) =` with immediates does
   not. 0xd60 = 3424 is the top of the period range and 0x1c = 28 the bottom, the same pair notes.c's
   find_note bounds use (0x35467/0x3546c).
   CONFIRMED: case 9 (0x35249) computes the nibble once and stores cut before retrig:
   `mov ebx,[ebx+0xb5]; and ebx,0xf; mov [eax+0x58],do_retrig; mov [eax+0x50],ebx; mov [eax+0x54],ebx`,
   i.e. `c->retrig = c->cut = a->fb5 & 0xf;` (right-to-left assignment, so +0x50 is written first).
   CONFIRMED: case 14 (0x352ae) is `and eax,0xf; inc eax; imul eax,[ebx+0x91];
   or byte [ebx+0x99],0x10; sub [ebx+0x8d],eax` - the multiplier is (fb5 & 0xf) + 1, and bit 0x10 of the
   0x99 flag word is set with it.
   do_cut is 1 byte off: WCC emits the switch table at 0x35142 after a 2-byte alignment nop (`8b c0`);
   our WCC pads with 3 (`8d 40 00`). Five switch spellings (plain, masked, unsigned, unsigned char, a
   local for the switch value) all give the 3-byte pad - src/nearmiss.txt.
   Field names other than fb5, step and f2 (which player.c/automato.c already had) are ours. */

typedef struct channel_s {
    struct channel_s *pad00;      /* 0x00 audio.c's instrument pointer */
    int state;                    /* 0x04 audio.c's mod_resample switch; set_extended case 13 zeroes it */
    unsigned pos;                 /* 0x08 sample position, 8.8; set_offset stores fb5 << 16 (0x353d7) */
    int pad0c;                    /* 0x0c audio.c's step */
    int pitchrow;                 /* 0x10 pitch_table row, scaled by 0x150 (0x35044) */
    int volume;                   /* 0x14 -> set_current_volume */
    int pitch;                    /* 0x18 the period the effects move, 0x1c..0xd60 */
    int pad1c;                    /* 0x1c audio.c's pitch, written by set_current_pitch */
    int note;                     /* 0x20 note number, 0xfe = none */
    int arp[3];                   /* 0x24, 0x28, 0x2c do_arpeggio's three pitches (`mov [eax+edx*4+0x24]`) */
    int arp_count;                /* 0x30 do_arpeggio's index, wraps at 3 (0x34fa2 `cmp ...,3; jl`) */
    int vibrato_pos;              /* 0x34 into the 64-entry vibrato table, `& 0x3f` (0x34f45) */
    int vibrato_depth;            /* 0x38 fb5 & 0xf, the multiplier (0x34f53 `imul edx,[ebx+0x38]`) */
    int slide;                    /* 0x3c per-tick pitch delta */
    int porta_target;             /* 0x40 period to slide to */
    int porta_delta;              /* 0x44 per-tick period delta */
    int volume_delta;             /* 0x48 per-tick volume delta */
    int vibrato_delta;            /* 0x4c fb5 >> 4, added to vibrato_pos */
    int cut;                      /* 0x50 cut counter */
    int retrig;                   /* 0x54 retrig / late-start counter */
    void (*handler)(struct channel_s *c); /* 0x58 the per-tick handler the set_ functions install */
} channel_s;                      /* 0x5c (player.c's stride; its view names these fields differently) */

/* The automaton (player.c's `a` at 0x84cbc). Only the fields the effects touch are declared. */
typedef struct automaton {
    short step;                   /* 0x00 read as `movsx word` by set_extended case 6 (0x351fe) */
    short f2;                     /* 0x02 read as `movsx word` by set_extended case 6 (0x35207) */
    unsigned char pad04[0x89];    /* 0x04-0x8c (WCC packs at 1 byte, so f8d is unaligned) */
    int f8d;                      /* 0x8d mod_play_once's "no new note"; case 14 subtracts from it */
    int f91;                      /* 0x91 init_automaton's 6; case 14 multiplies by it (0x352b8) */
    int pad95;                    /* 0x95 */
    int f99;                      /* 0x99 flag word: bit 1 speed, 2 skip, 4 fastskip, 8 ?, 0x10 ?.
                                   commands.c only ever writes it bytewise (`or byte ptr [...+0x99]`,
                                   0x35389/0x353ac/0x353c3/0x35240/0x352bf) and automato.c/player.c treat
                                   the same 4 bytes as one int; both spellings compile the same here. */
    int f9d, fa1, fa5;            /* 0x9d speed, 0xa1 skip, 0xa5 fastskip */
    int pad21;                    /* 0xa9 */
    int fad;                      /* 0xad pitch for the current note; set_portamento/set_portaslide's target */
    int pad21b;                   /* 0xb1 */
    int fb5;                      /* 0xb5 the effect argument */
    int fb9, fbd, fc1;            /* 0xb9, 0xbd set by case 6; 0xc1 its countdown */
} automaton;

extern int pitch_table[];                    /* 0x6a4f8, notes.c (REKEN's _pitch_table), 84 dwords a row */
extern int vibrato_table[64];                /* 0x6a3f4, 64 dwords (0x34f4c); no REKEN name for it */

extern void set_current_pitch(channel_s *c, int pitch);   /* 0x2a5fb, audio.c */
extern void set_current_volume(channel_s *c, int v);      /* 0x2a609, audio.c */
extern void reset_note(channel_s *c, int v, int p);       /* 0x2a5d4, audio.c */
extern void debugmsg(const char *fmt, ...);               /* 0x1f063, WINLIB rctools.c; cdecl */

/* 0x34ef2, a one-byte `ret` (REKEN's commands.c lists do_nothing_ here): the handler for effects 7
   and 8, and what do_latestart and player.c install. */
void do_nothing(channel_s *c)
{
}

/* CONFIRMED: do_slide adds its delta to the period and pushes it, with no clamp at all (0x34ef7
   `add [eax+0x18],edx` straight into 0x34efc's set_current_pitch). */
void do_slide(channel_s *c)
{
    c->pitch += c->slide;
    set_current_pitch(c, c->pitch);
}

void set_upslide(automaton *a, channel_s *c)
{
    c->handler = do_slide;
    if (a->fb5)
        c->slide = a->fb5;
}

/* CONFIRMED: the negate is a separate store, `mov [edx+0x3c],eax` (0x34f34) then `neg dword
   [edx+0x3c]` (0x34f37) - writing `c->slide = -a->fb5` gives one store and does not match. */
void set_downslide(automaton *a, channel_s *c)
{
    c->handler = do_slide;
    if (a->fb5) {
        c->slide = a->fb5;
        c->slide = -c->slide;
    }
}

/* CONFIRMED: the position is advanced then masked (`add [ebx+0x34],eax` + `and [ebx+0x34],0x3f`,
   0x34f42/0x34f45), and the table value is scaled by an arithmetic signed divide by 256 (0x34f57-
   0x34f61 `sar edx,0x1f`, `shl edx,8`, `sbb eax,edx`, `sar eax,8`), so the product is `int` and the
   shift is `>> 8`, not `>> 8` on an unsigned. */
void do_vibrato(channel_s *c)
{
    c->vibrato_pos += c->vibrato_delta;
    c->vibrato_pos &= 0x3f;
    set_current_pitch(c, c->pitch + vibrato_table[c->vibrato_pos] * c->vibrato_depth / 256);
}

void set_vibrato(automaton *a, channel_s *c)
{
    c->handler = do_vibrato;
    if (a->fb5) {
        c->vibrato_delta = a->fb5 >> 4;
        c->vibrato_depth = a->fb5 & 0xf;
    }
}

/* CONFIRMED: the counter wraps by a store, not a modulus (`inc [eax+0x30]`, `cmp [eax+0x30],3`,
   `jl`, `mov [eax+0x30],0`, 0x34f9f-0x34fa8), and the tail jumps into do_slide's
   set_current_pitch (0x34fb6 `jmp 0x34efd`) - WCC's tail merge of `set_current_pitch(c, c->pitch)`. */
void do_arpeggio(channel_s *c)
{
    if (++c->arp_count >= 3)
        c->arp_count = 0;
    set_current_pitch(c, c->arp[c->arp_count]);
}

/* CONFIRMED: the handler is installed LAST, after the three pitches and the counter reset (0x350a2),
   and both range warnings only print - the code continues and indexes pitch_table anyway (0x35003
   `jl 0x3501c` joins the next check). `sar` for the high nibble, so the signed shift.
   The two `imul eax,[edx+0x10],0x150` at 0x35044/0x3504b are one row product per lookup, and the
   third lookup folds it into the index (0x35094 `mov eax,[ebx+eax*4+0x6a4f8]`); WCC's choice. */
void set_arpeggio(automaton *a, channel_s *c)
{
    if (!a->fb5)
        return;
    if (c->note == 0xfe) {
#line 156 "commands.c"
        debugmsg(" %s(%d) : warning : No note present for arpeggio\n", "commands.c", __LINE__);
        return;
    }
    if ((a->fb5 >> 4) + c->note >= 0x54) {
#line 164 "commands.c"
        debugmsg(" %s(%d) : warning : note 1 out of range\n", "commands.c", __LINE__);
    }
    if ((a->fb5 & 0xf) + c->note >= 0x54) {
#line 168 "commands.c"
        debugmsg(" %s(%d) : warning : note 2 out of range\n", "commands.c", __LINE__);
    }
    c->arp[0] = (pitch_table + c->pitchrow * 84)[c->note];
    c->arp[1] = (pitch_table + c->pitchrow * 84)[(a->fb5 >> 4) + c->note];
    c->arp[2] = (pitch_table + c->pitchrow * 84)[(a->fb5 & 0xf) + c->note];
    c->arp_count = 0;
    c->handler = do_arpeggio;
}

void do_slidevol(channel_s *c)
{
    c->volume += c->volume_delta;
    set_current_volume(c, c->volume);
}

/* CONFIRMED: the delta is the high nibble minus the low nibble, both read from fb5 separately
   (0x350cb/0x350d1 two loads, `sar ebx,4`, `and eax,0xf`, `sub ebx,eax`), and unlike the other
   commands there is no fb5 != 0 guard - a zero argument stops the slide by setting the delta to 0. */
void set_slidevol(automaton *a, channel_s *c)
{
    c->handler = do_slidevol;
    c->volume_delta = (a->fb5 >> 4) - (a->fb5 & 0xf);
}

/* CONFIRMED: the countdown fires at zero or below (`dec`, `cmp ...,0`, `jg` past, 0x350e9-0x350f0),
   the note is restarted with the channel's own pitch and note, and the counter is then reloaded
   from cut+0x50 (0x350fd `mov edx,[ecx+0x50]`, 0x35100 `mov [ecx+0x54],edx`). */
void do_retrig(channel_s *c)
{
    if (--c->retrig <= 0) {
        reset_note(c, c->note, c->pitch);
        c->retrig = c->cut;
    }
}

/* Same countdown as do_retrig, but instead of reloading it the handler becomes do_nothing, so the
   note starts once and the effect is done (0x35120 `mov dword [ecx+0x58],0x34ef2`). */
void do_latestart(channel_s *c)
{
    if (--c->retrig <= 0) {
        reset_note(c, c->note, c->pitch);
        c->handler = do_nothing;
    }
}

void do_cut(channel_s *c)
{
    if (c->cut) {
        if (--c->cut == 0)
            set_current_volume(c, 0);
    }
}

/* The extended (14.x) commands. CONFIRMED: switch on fb5 >> 4, default empty; the pitch cases clamp
   with two conditional stores each (`cmp [eax+0x18],0xd60; jge` + store, `cmp edx,0x1c; jle` + store,
   0x351ad-0x351d7) and case 2 jumps into case 0's clamp (0x351e7 `jmp 0x351ad`), which is WCC's tail
   merge of the clamp written in both arms. Case 6 is a two-part effect: with no argument it copies
   the automaton's step and f2 into fb9/fbd (0x351fe/0x35207 `movsx` word loads), otherwise it starts
   or counts down fc1 and only then raises flag bit 8 (0x35240 `or byte [ebx+0x99],8`). */
void set_extended(automaton *a, channel_s *c)
{
    switch (a->fb5 >> 4) {
    case 0:
        c->pitch += a->fb5 & 0xf;
        c->pitch = c->pitch < 0xd60 ? c->pitch : 0xd60;
        c->pitch = c->pitch > 0x1c ? c->pitch : 0x1c;
        set_current_pitch(c, c->pitch);
        break;
    case 1:
        break;
    case 2:
        c->pitch -= a->fb5 & 0xf;
        c->pitch = c->pitch < 0xd60 ? c->pitch : 0xd60;
        c->pitch = c->pitch > 0x1c ? c->pitch : 0x1c;
        set_current_pitch(c, c->pitch);
        break;
    case 3:
    case 4:
        break;
    case 5:
        c->pitchrow = a->fb5 & 0xf;
        break;
    case 6:
        if (!(a->fb5 & 0xf)) {
            a->fb9 = a->step;
            a->fbd = a->f2;
            break;
        }
        if (!a->fc1)
            a->fc1 = a->fb5 & 0xf;
        else
            a->fc1--;
        if (a->fc1 <= 0)
            break;
        a->f99 |= 8;
        break;
    case 7:
    case 8:
        break;
    case 9:
        c->retrig = c->cut = a->fb5 & 0xf;
        c->handler = do_retrig;
        break;
    case 10:
        c->volume += a->fb5 & 0xf;
        break;
    case 11:
        c->volume -= a->fb5 & 0xf;
        break;
    case 12:
        c->cut = a->fb5 & 0xf;
        c->handler = do_cut;
        break;
    case 13:
        c->state = 0;
        c->retrig = a->fb5 & 0xf;
        c->handler = do_latestart;
        break;
    case 14:
        a->f8d -= ((a->fb5 & 0xf) + 1) * a->f91;
        a->f99 |= 0x10;
        break;
    case 15:
    default:
        break;
    }
}

void do_portamento(channel_s *c)
{
    if (c->pitch < c->porta_target) {
        c->pitch += c->porta_delta;
        c->pitch = c->pitch >= c->porta_target ? c->porta_target : c->pitch;
    } else if (c->pitch > c->porta_target) {
        c->pitch -= c->porta_delta;
        c->pitch = c->pitch <= c->porta_target ? c->porta_target : c->pitch;
    }
    set_current_pitch(c, c->pitch);
}

/* CONFIRMED: the speed comes from fb5 and the target from fad, each guarded separately (0x35311,
   0x35323) - so `4 x0` keeps the speed and `4 00 x` keeps the target. */
void set_portamento(automaton *a, channel_s *c)
{
    c->handler = do_portamento;
    if (a->fb5)
        c->porta_delta = a->fb5;
    if (a->fad)
        c->porta_target = a->fad;
}

void do_portaslide(channel_s *c)
{
    do_portamento(c);
    do_slidevol(c);
}

void set_portaslide(automaton *a, channel_s *c)
{
    c->handler = do_portaslide;
    if (a->fad)
        c->porta_target = a->fad;
    c->volume_delta = (a->fb5 >> 4) - (a->fb5 & 0xf);
}

void do_vibratoslide(channel_s *c)
{
    do_vibrato(c);
    do_slidevol(c);
}

void set_vibratoslide(automaton *a, channel_s *c)
{
    c->handler = do_vibratoslide;
    c->volume_delta = (a->fb5 >> 4) - (a->fb5 & 0xf);
}

void set_speed(automaton *a, channel_s *c)
{
    a->f9d = a->fb5;
    a->f99 |= 1;
}

void set_skip(automaton *a, channel_s *c)
{
    a->f99 |= 2;
    a->fa1 = (a->fb5 >> 4) * 10 + (a->fb5 & 0xf);
}

void set_fastskip(automaton *a, channel_s *c)
{
    a->fa5 = a->fb5;
    a->f99 |= 4;
}

void set_offset(automaton *a, channel_s *c)
{
    c->pos = a->fb5 << 16;
}

void set_volume(automaton *a, channel_s *c)
{
    set_current_volume(c, a->fb5);
}

/* 0x353f0 (REKEN's commands.c mod_init_effects_, 1:0x20052): the effect table, in the game's store
   order (14 before 13). */
void mod_init_effects(void (**t)(automaton *, channel_s *))
{
    t[0] = set_arpeggio;
    t[1] = set_downslide;
    t[2] = set_upslide;
    t[3] = set_portamento;
    t[4] = set_vibrato;
    t[5] = set_portaslide;
    t[6] = set_vibratoslide;
    t[7] = (void (*)(automaton *, channel_s *))do_nothing;
    t[8] = (void (*)(automaton *, channel_s *))do_nothing;
    t[9] = set_offset;
    t[10] = set_slidevol;
    t[11] = set_fastskip;
    t[12] = set_volume;
    t[14] = set_extended;
    t[13] = set_skip;
    t[15] = set_speed;
}
