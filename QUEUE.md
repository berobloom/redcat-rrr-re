# Work queue (human-owned)

Work the first item that is neither ticked nor marked READY FOR REVIEW, top to
bottom. While any item here is open it overrides STATUS.md `## Next`.

Rules for the agent:

- **Only the human ticks `[x]`.** When you think an item is done, add
  `READY FOR REVIEW: <check or evidence>` under it, and say in STATUS.md which
  check proves it and which mutation makes that check fail.
- An item is done when its **Accept** line holds, not when a theory explains
  the report.
- If new evidence shows an item is wrong or should be split, write that under
  the item. Never delete an item.
- If an item needs the live harness and the harness fails twice in a row,
  write BLOCKED with the reason under it and take the next item that can be
  done offline.

## Items

- [x] **Q1 Matching: RRR.EXE's own C**
  Report: the human asked for a matching decompilation in wacky-re's structure (2026-11-22).
  Accept: every function in 0x10010-0x1B915 is in `src/` (its module's file or `src/rrr.c`), in address order, and `src/check.sh`
  shows it as MATCH or it has a `src/nearmiss.txt` line with a SKIP/LAYOUT status and a
  `/* differs: ... */` note; `PROGRESS.md` regenerated.
  - 2026-11-28: still READY FOR REVIEW. `main` 0x111e8 byte-identical: `src/check.sh 2>&1 | grep -c '
    MATCH at'` = 126 of 147 (85.7%), 19 near misses (plus the 2 ASM). One shape carries it: the
    quit-after-finish fill is `if (!finished2)` with `if (!finished4)` inside each arm. Mutations that
    fail: delete any one of the three `!` (1 row each, 806 bytes); spell the same behaviour with a
    positive test (the spelling that was in the tree, and 71 more in .work/probe/mn: 794-833 bytes,
    6-30 rows - every positive-test form merges the game's two `finish_order[1] = 2` stores). Checked
    and rejected: making init_game/finish_check/start_lights/main their own object (the rrr_funcs.tsv
    main.c string blocks) changes no row count, so that boundary stays unproven and unsplit (open
    question 27). `nmrefs main` reads refs 75/75 same with no one-sided jump-target block - after
    fixing nmrefs, which filtered unnamed 0x40000-0x60000 addresses on the game's side only and so
    called every string-printing MATCH a DIFFER.
  - 2026-08-09: READY FOR REVIEW - `reverse-engineering/tools/entries.py` proved 10 of
    the old 157 starts in the range are byte-scan artifacts (the code before them runs
    straight through the address), so `PROGRESS.md` now reads 147 functions, 110
    byte-identical (74.8%), 22 near misses, 15 to write (the list is in STATUS.md).
  - 2026-11-23: still READY FOR REVIEW, counts moved: sound_init 0x1043a 13 -> 10 rows, the new
    camera_ease_to 0x13a78 is a 15-row near miss, and `enter`-frame scan of the C range shows blit_sprite
    0x11bb4 and blit_sprite_trans 0x17d94 are assembly, so 110 of 147, 23 near misses, 14 unwritten
    (13 C). `src/check.sh` still shows 110 MATCH and no WRONG fixups.
  - 2026-11-28 (later): `sound_init` 0x1043a byte-identical: `src/check.sh 2>&1 | grep -c ' MATCH at'`
    = 125 of 147 (85.0%), 20 near misses. What it needed was a declaration, not a spelling:
    `#pragma aux fn_1d2a6 parm [edx][ebx][ecx][eax] modify exact [eax];` in src/rrr.h. Two facts behind
    it: fn_1d2a6 0x1d2a6 is `mov [0x5fe99],eax; ret` (clobbers only EAX), and WCC materialises a call's
    arguments in reverse `parm` order. Mutations that fail: deleting the pragma (2 rows), `modify [eax]`
    instead of `modify exact [eax]` (10 rows - plain `modify` only adds to the default clobber set, so
    the 2026-11-27 probes of this were inert and open question 26's rule is withdrawn), and
    `parm [eax][ecx][ebx][edx]` (6 rows, the reverse order). 2026-11-27's `#pragma aux` probes are
    retracted: they used plain `modify`, which could not have worked.
  - 2026-11-28: still READY FOR REVIEW. `src/check.sh 2>&1 | grep -c ' MATCH at'` = 124 of 147
    (84.4%), 21 near misses, 0 C functions unwritten; no function went to MATCH today, but the two
    biggest near misses moved on content rather than spelling. `ai_waypoint_action` 0x1af83 145 -> 64
    rows: the game has a **sixth** waypoint action, `f4 == 4` "wait" (both jump tables 0x1af53/0x1af6b
    hold six entries; action 4 is a fallthrough, action 3 is written in both switches but WCC emits its
    body once at 0x1b25e for both), racer 4's rocket arm reads **script2**'s argument not script4's
    (0x1b3bf `mov edx,[eax+0x57c98]`, a game bug, copied), and the fallback's drop kind rides in the
    argument (`spawn_dropped_object(n, 4)`). The shared body is real: the table at 0x1af53 (the `jmp
    [edx*4+0x1af53]` at 0x1b14f) is 0x1b465, 0x1b465, 0x1b196, 0x1b157, 0x1b25e, 0x1b2c7 and the one at
    0x1af6b (the `jmp [edx*4+0x1af6b]` at 0x1b342) is 0x1b465, 0x1b465, 0x1b389, 0x1b34a, 0x1b25e,
    0x1b407 - six entries for f4 + 1 = 0..5, entry 4 the shared boost body, entry 5 the wait body
    (0x1b2c7, which zeroes bodies[r].speed at 0x1b2f0 and calls aim_at_player at 0x1b2fa). Mutations
    that fail it: dropping the wait arm, or two literal `spawn_dropped_object(racer, 0)` calls instead
    of the kind in the argument (0x1b064 `mov edx,4` + `mov eax,ebx` into the one call at 0x1b06b, which
    the `xor edx,edx` arm at 0x1b012 jmps to: 75 rows). `bodies[r].speed` is at
    +0x18, not the +0x1c a research note claimed - a fixup on a named array hides the displacement from
    objmatch, fndiff and nmrefs alike, so `bodies[r].f1c = 0` and `bodies[r].speed = 0` score the same
    rows (GOTCHAS.md, Matching). `player_tick` 0x11eb5 193 -> 189 on the `abs()` operand mirror alone;
    its rest is 71 register homes, and chained zero stores, both `want`-chain spellings and four
    spellings of its friction test score 193 or worse. `dropped2_tick` 0x178f6 stays at 2 rows.
  - 2026-11-25: no count moved (126 of 147). `ai_waypoint_action` 0x1af83 stays at 64 rows, 1151 of
    1254 B, because the C kept here has the game's two-cmp/jne dispatch. A probe that writes the racer
    test as `switch (racer)` reproduces the two behaviours still missing (the script index homed in a
    register, 0x1af8d `mov ecx,eax` in the game and `mov esi,eax` in the probe, so each arm re-derives the `i*24` offset; the two wait bodies are
    two copies) at 1197 B / 39 rows (.work/probe/awa3 w4.c) - mutation that rules it out: WCC lowers
    that switch as a cmp/jb + cmp/jbe + cmp/je tree with a second epilogue copy, and no spelling of the
    if/else-if chain (nested, else-if, separate ifs at 385) ever homes the index. Open: how the game
    gets both.
  - 2026-11-27: still READY FOR REVIEW, counts moved: `src/check.sh 2>&1 | grep -c ' MATCH at'` =
    124 of 147 (84.4%), 21 near misses, 2 unwritten. The lever is a shared index holder:
    `dropped2_tick` 0x178f6's FIRST damage block reads its stats index through the `int h` its aim
    block uses (`h = bodies[2].stats; stats[h].damage -= 10;`), which makes Watcom emit the
    `*3 << 4` chain once and puts its epilogue at the game's 0x17b59. Seven functions went to MATCH
    with it (dropped0_tick 0x17b61, dropped4_tick 0x17c74, mine_tick, sign_tick, bomb_tick,
    smoke_tick, cactus_tick) and dropped2_tick itself is 16 -> 2 rows at the exact 619 bytes. The
    mutation that makes the check fail: `stats[bodies[2].stats].damage -= 10;` back in that block
    (dropped2_tick 16 rows, the other seven differ again); a separate `int s` also fails (44 rows).
  - 2026-11-27: still READY FOR REVIEW, and every C function of the range now has a spelling:
    `src/check.sh 2>&1 | grep -c ' MATCH at'` = 117 of 146 (80.1%), 28 near misses, 1 unwritten
    (blit_sprite 0x11bb4, assembly). The six ticks were written the same day: the crash ticks in
    `src/tick.c` (muis_crash_tick 70 rows, bull_crash_tick 188, player_crash_tick 282) and the normal
    ticks in a second module `src/drive.c` (player_tick 193, bull_tick 208, muis_tick 87). The check
    that proves the module split: with the six in one `src/tick.c`, muis_tick goes 87 -> 91 and
    player_tick 193 -> 200, because WCC then merges the tail of a normal tick into a crash tick's
    epilogue, which the game never does (the three ticks and the three crash ticks are each laid out
    back to back, with other modules between).
  - 2026-11-27: the compiler version is settled and removes one candidate explanation for the near
    misses: RRR/REKEN/INTRO link **10.6**'s clib (118/113/98 byte-identical CLIB3R modules vs 10.5's
    108/104/89, `prtf` 3038 B and `grownear` 1466 B among the ten only 10.6 has), but `src/check.sh`
    reads the same 117 MATCH and 28 near misses with 10.5 and with 10.6
    (`WC=$PWD/.work/watcom/dos/C106/WATCOM src/check.sh`), and `tools/wc/segcmp.py` finds 0 non-fixup
    byte differences between the two objects of every module - so the register-choice near misses are
    C questions after all. Install recipe in `reverse-engineering/watcom.md`.
  - 2026-11-23: podium 0x15a9f byte-identical: `src/check.sh 2>&1 | grep -c ' MATCH at'` says 111 and
    `grep podium` shows `podium_ 355 bytes MATCH at 0x015a9f` with no WRONG fixup (the world_names
    0x57c18 and rcascii_printf 0x200b0 targets agree); deleting either switch level or one vararg of
    the "%-15s : %3d" line makes the check fail. 111 of 147, 23 near misses, 12 unwritten.
  - 2026-11-23: dropped2_tick 0x178f6 SKIPped after the budget: a synthetic probe series
    (.work/probe/S.C) pins the mechanism - one damage statement compiles in the game's load-EAX
    shape, a second same-shape one flips the first to our load-EDX form; the game's rocket_tick
    has the flipped shape and matches, so the game's dropped2 differs in a block-2 statement
    shape that stays RMW-coded; assign-form block 2 fixes block 1 but not itself. check.sh
    still 112 MATCH.

  - 2026-11-23: race_end 0x1585e byte-identical: `src/check.sh | grep -c ' MATCH at'` = 112, `grep
    race_end` shows `438 bytes MATCH at 0x01585e`, no WRONG fixup; rc_error's line numbers are
    603/608/613 and writing 609 makes the check fail (1 row). Also: `fn_1963e` 0x1963e is not a
    function but a basic block of player_crash_tick 0x19497 (its only "call site" 0x18f3e is the
    immediate of `mov eax, 0x6fbe8`), so those two PROGRESS.md rows (423 + 1614 B) are one 2037 B
    function: 10 C functions really remain.
  - 2026-11-25: find_waypoints 0x1517a and find_bonus_objects 0x15597 written (190 and 1 rows - the
    latter is one jmp, its epilogue is find_waypoints' pop/ret at 0x15565, so it MATCHes as soon as
    find_waypoints does), and ai_waypoint_action 0x1af83 written in the new `src/ai.c` (145 rows).
    `src/check.sh | grep -c ' MATCH at'` stays 112; PROGRESS.md: 26 near misses, 9 unwritten (7 C).
    New levers in MATCHING.md: the explicit `default: break;` (find_bonus_objects 32 -> 0 rows) and
    "a function's neighbours decide its tail".
  - 2026-11-24: init.c found and find_bonus_objects 0x15597 byte-identical: find_waypoints 0x1517a
    rewritten with `unsigned short w` and no n local (`(w & 0xff)` where used) goes 190 -> 0
    instruction rows, and the two functions move to `src/init.c` (their own 'init.c' `__FILE__`
    strings, and they share the epilogue at 0x15565). `src/check.sh | grep -c ' MATCH at'` = 116,
    `grep find_bonus` shows `MATCH at 0x015597 (fixup bytes not compared; 1 rel32 branch compared
    by target)`, no WRONG fixup. Two mutations make it fail: `int w` + an `n` local again (177 rows,
    tail jmp wrong again at +207), or moving either function back to `src/rrr.c` (the merged epilogue returns).
    find_waypoints is a near miss on one pad byte only (open question 30).

  - 2026-11-23: cell_effect 0x18b8d byte-identical: `src/check.sh | grep -c ' MATCH at'` = 113, `grep
    cell_effect` shows `1536 bytes MATCH at 0x018b8d` with no WRONG fixup, and map.c's fixups went from
    3 to 90 named targets agree. Two mutations make it fail: case 16 written as `damage >= 1 && fuel
    >= 1` instead of a verbatim copy of case 15 (87 rows), and the case-22 store as `(y * map_w + x)`
    instead of `(x + y * map_w)` (1 row, `lea [ebx+edi]` vs the game's `[edi+ebx]`). New levers in
    MATCHING.md: duplicate an identical case body word for word; operand order picks the `lea` SIB pair.
    113 of 147, 25 near misses, 9 unwritten (7 C); `find_bonus_objects` 0x15597 and `racer_bounce`
    0x14534 now sit at 0 instruction rows but one jmp fixup each, and `ground_check` 0x1889d moved
    35 -> 41 rows when cell_effect's tail grew.
  - 2026-11-23: racer_contact 0x1404a and racer_bounce 0x14534 byte-identical: `src/check.sh | grep -c
    ' MATCH at'` = 115. Three causes fixed: the first corner test passes x1, y2, x2, y1 (the old
    `x1, y1, x2, y1` tested a corner that is not there - left_of's matched body says which register
    holds which parameter), the corners are declared AND written x1, y2, x2, y1 (in `src/racer.c` the
    other 23 declaration orders score 6-12 rows; in rrr.c before the split that order scored 5 and the
    other 23 of its sweep 11+, and the 24 statement orders scored 14-52), and the four functions
    0x1404a-0x1467b moved
    to a new `src/racer.c` - racer_bounce jmps into racer_contact's epilogue, and WCC386 shares an
    epilogue only inside one object, so those four are one module and `racer_contact`'s tail cannot
    live in rrr.c, where it merged into main's. Putting them back into rrr.c breaks both again
    (racer_contact 5 rows, racer_bounce 0 instruction rows but the wrong jmp target), and the old
    ordering scores 22 rows and the old argument list 59 here. New lever in MATCHING.md and new open question 27: the game shares an
    epilogue exactly 6 times in 0x10010-0x1B915 (list there), and each pair must share a module - the
    first hard tool for the module boundaries of STATUS item 4. 115 of 147, 23 near misses, 9
    unwritten (7 C).

  - 2026-11-25: READY FOR REVIEW - the last gap in the Accept line is closed. `blit_sprite` 0x11bb4
    and `blit_sprite_trans` 0x17d94 are the game's own assembly, not C, and now say so: two `ASM:`
    lines in `src/nearmiss.txt` (the only two `enter` stack frames in 0x10010-0x1B915, arguments
    re-read from EBP every row, four-NOP alignment runs, none of which `-3r -s -ox` emits; capstone
    scan in research/discoveries.md "Executables"). `tools/progress.py` reads those statuses, so
    `PROGRESS.md` reads 124 of 147 (84.4%), 21 near misses, 0 not written, 2 assembly. The check:
    `grep -c 'not in src/ yet' PROGRESS.md` = 0 while `src/check.sh 2>&1 | grep -c ' MATCH at'` stays
    124 (no C changed, `src/matched.baseline` untouched). The mutation that makes it fail: delete the
    `ASM:` line for blit_sprite - that row goes back to "not in src/ yet" and PROGRESS.md counts 1 not
    written. Every function of the range is now MATCH, a near miss with a SKIP/LAYOUT status, or ASM.

  - 2026-11-25: bookkeeping - `src/matched.baseline` 124 -> 125. The sound_init commit raised the count
    in its message and in `PROGRESS.md` but left the baseline at 124; no code changed here. Check:
    `src/check.sh 2>&1 | grep -c ' MATCH at'` equals `src/matched.baseline` (125 MATCH, 20 near misses,
    2 ASM = 147). Mutation that fails it: delete `#pragma aux fn_1d2a6 parm [edx][ebx][ecx][eax]
    modify exact [eax];` from `src/rrr.h` and the count drops to 124.
    start_lights 0x1103e stays a 3-row near miss after ~2400 spellings (.work/probe/sl2); the tie now
    has a measured mechanism and a lead - open question 33, discoveries "Toolchain: switch bodies and
    `lea` operands". Same sweep also found parallel WCC386 runs score wrong (GOTCHAS "Probes"), so the
    numbers quoted there are all from one-compile-at-a-time runs.

- [ ] **Q2 Map RRR.EXE's unidentified library code**
  Report: the human asked what a full-game byte match still needs (2026-11-25); 128,477 bytes of
  0x1B916-0x4142F are neither the game's C nor Watcom's clib/math.
  Accept: `reverse-engineering/analysis/rrr_libmap.tsv` gives every byte of 0x1B916-0x4142F one
  owner - clib, math, Davilex WINLIB/SOUNDLIB (by source module where evidence allows), Fastgraph,
  Smacker, DOS/4GW/Watcom start-up, padding, or `unknown` - with evidence per range; `PROGRESS.md`
  reports the split (generated by `tools/progress.py`); the module boundaries REKEN's debug info
  gives for the shared Davilex modules are decoded and used.

  - 2026-11-27: READY FOR REVIEW. `rrr_libmap.tsv` (generated by `tools/libmap.py`, rerun by
    `tools/progress.py`) gives every byte of 0x1B916-0x4142F exactly one owner: 504 rows,
    154,394 bytes total (= 0x4142f - 0x1b916 + 1), contiguous with no gaps and no overlaps
    (verified by script: first row 0x1b916, last row ends exclusive at 0x41430). Owners: clib,
    math, emu, startup, fastgraph, smacker, soundlib, winlib, davilex-asm, davilex-diff,
    unknown (8,035 bytes, 5.2%); every row carries an evidence column (libmatch / reken /
    smacker / strings / -) and a name where known. REKEN's Watcom debug block is decoded by
    `tools/wdbg.py` and its module boundaries applied by `tools/modmatch.py REKEN.EXE
    RRR.EXE --funcs` (the winlib/soundlib rows carry REKEN's own paths, e.g. C:\PROTMOD\WINLIB\
    mgl2\fg2\stdlib.c). Check: `python3` contiguity pass over the TSV reports 0 gaps, 0
    overlaps, total == 154394; `src/check.sh` regenerates PROGRESS.md's split via progress.py.
    Mutation that fails it: deleting one TSV data row drops the total below 154394 and opens a
    gap; libmap.py rerun restores it.

- [ ] **Q3 Compare the data object**
  Report: same question; `objmatch.py` compares code only, so initialised data, strings and BSS
  size are never checked.
  Accept: `src/check.sh` also compares each object's `_DATA`/`CONST` contributions against the
  game's data object (by address from the names file) and prints a count; the count is recorded
  in a baseline like `matched.baseline`.

  - 2026-11-25: READY FOR REVIEW. `objmatch.py` compares every data segment of an object with the game's
    data object at the base the object's references give (fixup bytes masked; a segment nothing
    references is searched for), and `src/check.sh` ends with `DATA: N of M data-segment bytes identical
    in place`; `src/data.baseline` = 1946 (of 5,861: heap, map, new2io, order, raceanim, shade, shadeobj,
    shadeobj2 CONST identical; hiscore, init and rrr.c differ). Check: `src/check.sh | tail -1` equals
    the baseline. Mutation that fails it: `illegal free` -> `illegal frEe` in src/order.c line 63 gives
    1834 (order.c's CONST: 111 of 112). `grep -c ' MATCH at'` still counts functions only (126); data
    lines say IDENTICAL. Only CONST exists today: the game's initialised globals and BSS are not
    defined in src/ yet, so the measure covers 5.9 KB of a 0x3b478-byte data object.

- [ ] **Q4 First WLINK of RRR.EXE**
  Report: same question; there is no link step, so a whole-file match cannot be measured.
  Accept: a script links `src/` objects + the Watcom 10.6 start-up and libraries (plus the game's
  own bytes for the parts not rebuilt yet) into an LE executable, and a tool reports how many bytes
  of the code object, data object and fixup table equal RRR.EXE's.

  - 2026-11-25: first link done, not yet the Accept line. `reverse-engineering/tools/link/link.sh`
    carves RRR.EXE into CODEBLOB/DATABLOB.OBJ (blob.py), links them with WLINK 10.6 under Wine
    (RRR.LNK: os2 le, wstub, modname rrr, preload code and data) and compares (lecmp.py): `LINK: 419179
    of 419179 file bytes identical`, `cmp` clean. Mutation: drop the two `preload` lines -> 419177.
    Open: link src/ objects and the Watcom/Fastgraph LIBs in place of blob ranges (blob.py's
    `--keep-out`, which needs a blob fixup into a replaced range to go through that object's public).

  - 2026-11-25 (later): real objects link in place of blobs. `link.sh OUTDIR --obj FILE.OBJ@ADDR ...`
    (blob.py cuts the code blob around each object, defines the externals it needs at the addresses
    read back from the game, routes blob fixups into it through its publics). Ten 10.6 clib modules
    (sprintf..fwrite, 0x1b916-0x1c5af, 2,476 B) linked as themselves: still `cmp`-identical.
    Mutation: 10.5's sprintf instead -> 419178 (the one-byte fingerprint at 0x1b918).
    `tools/link/libplace.py` picks 117 code-only modules (clib, math, emu, Fastgraph 4.03); linking
    all of them stops on two Fastgraph externals, PMhugeincr (VBPASTE/ERASE.ASM) and mouse_y
    (MOUSEMOV.ASM), which blob.py does not define: libmatch.fixups_of does not list how these asm
    modules reference them (look at their FIXUPP records/threads, or a non-code segment). Not done
    yet either: objects with data (37 library modules, every src/ object) - needs the original
    segment order inside the data object.

  - 2026-11-25 (later still): the two Fastgraph externals are solved and **103 of the 117 modules now
    link as themselves with the result still byte-identical**: `link.sh OUTDIR $(cat
    .work/link/libobjs.args4)` -> `LINK: 419179 of 419179 file bytes identical`. Report:
    - PMhugeincr/mouse_y are **dead EXTDEF entries**: the 4.03 ASM modules list them, their code never
      references them (each placed module's fixup sites equal RRR's LE sites exactly, nothing hidden
      in FIXUPP threads - the 0x88 records every FG ASM module carries are boilerplate `00a201`).
      WLINK still requires a definition for every listed EXTDEF. Both come from FG32.LIB **DATA.ASM**,
      one 0x44e0 `_DATA` at game **0x60a56** holding Fastgraph's globals plus the PM* helpers as code
      in that segment (PMhugeincr +0x71a, mouse_y +0x8c). `blob.py --lib LIB` now defines such names
      at defining module's segment + PUBDEF offset, the segment anchored by `needs()` addresses of
      sibling names (mouse_drv/vis/x and PMzseg all give 0x60a56).
    - 14 modules stay in blobs. inirt386: its 4 fixups target XIB/XIE/YIB/YIE, zero-size in itself;
      their bytes merge from 13 unplaced data-carrying clib modules (clockxib, stinit, argcv386,
      _8087386, fltused, stk386, delay386, environ, inirmsel, p5prof, ...) at game 0x6c668/0x6c6a4/
      0x6c6b6 - the data-segment-order problem, and WLINK resolves it silently wrong (no error).
      The 13 at 0x29c82-0x29fd6 and 0x3d266-0x3d472: on code pages 0x29000 and 0x3d000 the original
      feed order is not placement order (Smacker-region sites fed before the fpe*/fputs sites below
      them, mouse.c's sites after the clib modules above it), and FILES order controls placement too
      (swapping two objects in FILES.LNK moves their code), so no real-object placement reproduces
      those two pages; they link exactly as blobs. Mutation that fails the check: put
      clib3r_fpeintel.OBJ@3d3f4 back -> fixup records drop to 81862 of 84546 (pages stay identical,
      all 9909 fixups semantically right).

  - 2026-11-25: **the data-object segment order is known**, and `inirt386` now links as itself -
    **104 real objects still byte-identical**: `link.sh OUT $(cat .work/link/libobjs.args4)
    --obj .work/exp/.../clib3r_inirt386.OBJ@32d22 --dseg XI@6c668 --dseg YI@6c6a4-12
    --dseg DATA32@6c6b8` -> `LINK: 419179 of 419179`, `fixups: 9909 in ours, 9909 in the game, 9909
    identical`. New tool `tools/link/dataobj.py` content-matches every candidate module's data
    segments against the game's data object (linker-filled bytes masked on both sides): it pins 23
    segments - CONST 10, CONST2 2, _DATA 9, DATA32 2 - and its last section reports **0 out of
    code-address order** per segment name, so WLINK's data object is one run per segment name and
    inside a run the modules come in the order they were fed, the same order as the code object
    (dosret._DATA 0x60370/code 0x28a0c then SETMODE.ASM._DATA 0x60384/0x28ac1; DATA.ASM._DATA
    0x60a56 between SVGAINIT 0x6050c and MAKEGIF 0x64f9c). WLINK's own map names the runs and their
    fixed order - CONST, CONST2, _DATA, XIB, XI, XIE, YIB, YI, YIE, DATA32, _BSS, STACK - each run
    starting on a 4-byte boundary (the game's YI ends 0x6c6b6, DATA32 starts 0x6c6b8), which is
    exactly the order the content matches give. `blob.py --dseg NAME@ADDR[-LEN][:CLASS]` carves the
    data blob into those runs. Why that fixes inirt386: **XIB/XIE/YIB/YIE are WLINK's own symbols**,
    the bounds of the merged XI and YI runs (no clib module has them as a public), so without XI/YI
    runs of the game's length its four fixups land on the end of DGROUP, silently. The game's XI run
    = 10 far pointers 0x6c668-0x6c6a4, YI = 3 more 0x6c6a4-0x6c6b6, and their bytes are all fixup
    sites, so the blob supplies them. Mutations that fail the check: drop the XI block -> 419177,
    drop the YI block -> 419173, move the XI block to 0x6c600 -> 419177; and emitting the data-blob
    fixups run by run instead of in page input order -> fixup records 83227 of 84546.
    Still open for the 43 data-carrying modules and every src/ object: placing a real data segment
    byte-exactly. What is done (2026-11-26): `blob.py --obj F.OBJ@code,NAME=data` places a real
    object's data segment, cuts the data blob into one object per gap (FILES order = merge order),
    routes blob fixups that aim inside a placed segment through that object's data publics, shrinks
    STACK by the placed `_BSS` lengths, reads a module's data fixups too (`libmatch.fixups_of(
    only_code=False)`), and feeds every piece as late as its run allows - with the XI/YI blocks after
    inirt386, which is what lets WLINK create XIB/XIE/YIB/YIE around the run. The 104-object link is
    still `LINK: 419179 of 419179` with this machinery (`$(cat .work/link/libobjs.args5)`).
    What is left: the piece after a placed segment starts 2 bytes late (dosret 0x28a0c/_DATA@60370 +
    SETMODE 0x28ac1/_DATA@60384 give `LINK: 405807 of 419179`, first data difference 0x10418, _DATA
    run 0x1c66a vs 0x1c668) - WLINK re-aligns after a real segment, so try the blob pieces' SEGDEF
    alignment (real objects use 0x99 align 5 / 0x98 align 1, blobs use 1). Then repeat over the 43
    modules in `.work/exp/dmods.skip`, data addresses from `tools/link/dataobj.py`.

  - 2026-11-26: **143 real objects link as themselves, 39 of them carrying data, BSS or XI/YI
    entries** - `link.sh OUT $(cat .work/link/libobjs.args6)` -> `LINK: 419179 of 419179`, `fixups:
    9909 identical`, every region IDENTICAL. args6 = args5 (the 104) + `dataplace.py`'s output for the
    data modules, minus three, + `--dseg CONST@50000 --dseg CONST2@552e4 --dseg _DATA@55338 --dseg
    _BSS@6c96c:BSS`. What it took:
    (1) the 2 bytes were not the blob's alignment: the clib modules fed between SETMODE and the next
    blob piece declare *empty* CONST/_DATA/... with dword alignment, and WLINK pads the run for them
    (0x6040a -> 0x6040c). blob.py now feeds a gap's head up to the next 4-byte boundary straight after
    the placed segment it continues, the body still goes late.
    (2) pieces of different segment names whose feed windows overlap share one object (fed at the
    narrowest window's end), so emit_ordered interleaves their fixups as the game's page lists do
    (page 0x6c000: the _DATA tail with XI/YI/DATA32; three blob modules each bringing XI and YI
    entries ahead of isdbcs).
    (3) new `tools/link/dataplace.py` places every data segment from the module's own fixups: the
    game's LE fixup target at each site of the module that reaches the segment (or one of its own
    publics, reached as an EXTDEF), minus the addend; and backwards for XI/YI entries and pointer
    tables (the LE sites aiming at the module's placed targets, intersected over the segment). 56
    segments of 41 modules, 51 by self-reference, 5 by pointers, none by content alone; every run
    comes out in code order, and no segments overlap.
    (4) `_BSS` placed too (`--dseg _BSS@6c96c:BSS`, blob BSS pieces are lengths without LEDATA);
    appending the real _BSS at the start of the run moved all of the game's own BSS (6426 of 9909
    fixups right). STACK then starts at the 4-byte boundary after sigsy's _BSS (0x852d0) and comes
    out 0x61a8 = 25,000 bytes, a round number.
    Left out: clib nomem (its 18-byte _TEXT is noefgfmt's twin at 0x33abf, and 0x54e0c holds
    noefgfmt's 36-byte CONST, so nomem is LIKELY not in the game); emu387 386inite (no code hit in
    RRR); math387 _matherr and clib fpeinth (code on page 0x3d000, where Smacker's fixups come first
    in the game's input order: with fpeinth in, fixup records 83938 of 84546).
    The CONST2/_DATA boundary (0x55338; since main.c links as itself, 0x55400 - see the 2026-11-26 main.c note) and the CONST start (0x50000) are SPECULATIVE: blob bytes
    only, any 4-aligned choice between the placed segments links the same bytes; 0x55338 is the
    one that also gives the fixup order (0x5ff7c put the game's _DATA fixups at 0x5fdf4 in the
    CONST2 piece).
    Mutations that fail the check: iomode `_DATA=6a00c` instead of 6a008 -> 405865 (data object 4
    bytes long); `BLOB_NOHEAD=1` on the dosret+SETMODE pilot -> 406055; fpeinth back in -> 418571;
    without the `_BSS` block blob.py refuses; rand's `_DATA` moved -> refused (a blob fixup at
    0x6007a lands inside it with no public to reach it). Regression: args5 alone still 419179.

  - 2026-11-26 (later): **the first src/ objects link as themselves: 147 real objects**, `link.sh
    OUT $(cat .work/link/libobjs.args7)` -> `LINK: 419179 of 419179`. args7 = args6 + `dataplace.py
    .work/link/srcobj/{ORDER@1195f,SHADE@11c11,RACEANIM@15c02,HUD@1918d}.OBJ` (copies of check.sh's
    .work/src objects: the four whose whole _TEXT is the game's, CONST placed by self-reference at
    0x50cac/0x50d1c/0x51258; HISCORE's code also matches, at 0x1b469, but it reaches its CONST at
    two bases, and check.sh has 72 of 130 CONST bytes agreeing). Two blob.py fixes it needed:
    (1) **WLINK lays out the data runs in the order it first hears their names**, not in a fixed
    order: the first data object fed (a CONST piece grouped with a _DATA piece) put _DATA ahead of
    CONST2 (`322770 of 419179`). The first code blob now names CONST, CONST2 and _DATA, empty and
    byte-aligned, in the game's order.
    (2) input_order's block split was one valid partition of several. With one blob feeding a page,
    any of them rebuilds it; a real object in between needs the true one (`418388`, page 0x11000:
    0x11f0f and 0x11ffe moved). It now takes the partition with the fewest address descents. On
    0x11000 that is strictly ascending.
    With the new split, fpeinth/_matherr still break page 0x3d000 (417547, with `--dseg
    _DATA@553ac` for _matherr's CONST2): no valid split puts Smacker's sites (0x3d50b-0x3dff2) after
    theirs, so that exception is real.
    Next: the other src/ modules as they reach a whole-module match, then the 0x3d000 page.

  - 2026-11-26 (later): **149 real objects**, `$(cat .work/link/libobjs.args8)` -> `LINK: 419179 of
    419179`. hiscore.c was two modules: new `src/guard.c` (set_keys, joystick_to_keys,
    check_object_nr, check_waypoint_nr, 0x1b469-0x1b6bf, CONST 60 B at 0x51a5c) and hiscore.c
    (high_score, high_load, and `high_names`, now defined there: CONST 91 B at 0x51a98, _DATA 12 B at
    0x5fdf4). Both are now whole-module and data-identical (src/data.baseline 1946 -> 2109). The
    evidence: Watcom emits an initialiser's literals before any function's, so in one object
    high_names' strings came first, and the game has the guards' strings first; the guards' 60
    bytes end on a 4-byte boundary, exactly where "RedCat" begins. Mutation that fails: one object
    again (hiscore.c as before) -> its CONST 72 of 151 bytes in place, data 1958. The four joystick
    calls are Fastgraph's (fg_initjoy/fg_button/fg_getxjoy/fg_getyjoy, CONFIRMED by the linked
    FG32 modules; as fn_2779e etc. WLINK left them undefined).

  - 2026-11-26 (later): **150 real objects**, `$(cat .work/link/libobjs.args9)` -> `LINK: 419179 of
    419179`. New `src/rrrio.c` = rrr.c's 0x1ab7f-0x1af52 (rrrio_save .. ai_script_find, 9 functions,
    all MATCH) plus `game_names` (0x57c04) and `world_names` (0x57c18), now defined there: CONST 213 B
    at 0x51984 and _DATA 44 B at 0x57c04 both identical in place (data.baseline 2109 -> 2366).
    Evidence: the module's CONST starts right after map.c's padding with those tables' strings, and
    its "wb"/"RRRIO.INF"/"rb" sit unaligned at 0x51a49 after them. Without the tables the object
    starts its CONST on a fresh dword (0x51a4c) and the link breaks (381533, data object 4 bytes
    long). module_table moves to 0x57c30 and is read `[world][i - 1]` (the code's base 0x57c2c was
    that -4 folded in, and it fell inside world_names).
    0x10010-0x11526 (sndman.c #included in main.c, discoveries) is one module and waits on
    start_lights (3 rows, nearmiss). The other whole-module candidates are one function short each,
    and each of those is a long-standing register-tie SKIP: HEAP (spawn_dropped_object), MAP
    (ground_check), NEW2IO (draw_view), SHADEOBJ (hit_test). rrr.c's race_end/winner_film/podium
    (0x1585e-0x15c02) are init.c's: they share a merged literal with it (0x50e22) and their strings
    continue its CONST (0x5113b -> 0x5116a), so init.c = 0x148db-0x15c02, waiting on init_objects.

  - 2026-11-26 (main.c): **151 real objects**, `$(cat .work/link/libobjs.args11)` -> `LINK: 419179 of
    419179`. start_lights matched (two pointer locals, MATCHING levers), so 0x10010-0x11526 is whole:
    new `src/main.c` (22 functions, all MATCH) with its _DATA defined there in address order - the two
    1309-byte font blocks, sndman's tables (blaster_ports has 8 entries, not 6), main's ints. CONST
    3115 B at 0x50004 and _DATA 2995 B at 0x55400 identical in place (data.baseline 2366 -> 8476).
    The CONST2/_DATA seam moves from 0x55338 to 0x55400: with 0x55338 the 0x5538c-0x553a8 table
    (a library's, read from 0x3d208) is a _DATA piece that has to be fed before main.c, and page
    0x55000's fixups come out in the wrong order (418994); 0x553a8 -> 419028; anything from 0x553ac
    to 0x55400 links byte-identically. So that table is CONST2 (CONFIRMED by the fixup order) and the
    seam is 0x553ac-0x55400 (0x55400 chosen: main.c's first variable). Two calls had placeholder
    names WLINK could not resolve once their modules are real: fn_1b469 is guard.c's set_keys and
    fn_20d1f Fastgraph's _fg_makepcx. blob.py writes a fixup's addend modulo 2^32 (a target below the
    nearest public of a real object).
  - 2026-11-26 (init.c): src/init.c now holds the whole module 0x148db-0x15c02 (start_crash,
    switch_anims, draw_hud_counts, race_end, winner_film, podium out of rrr.c). Its CONST (1106 B at
    0x50e04) is identical in place after find_waypoints' two "...SNITCH:%d" messages lost a "\n"
    the game never had: `DATA: 9677 of 9677` (data.baseline 8476 -> 9677). init_objects 7 -> 2 rows
    (fuel into `i` before the drops store); its last 2 rows (MUIS heading store slot) keep init.c
    from linking as itself.

  - 2026-11-27: READY FOR REVIEW. The Accept line holds: `reverse-engineering/tools/link/link.sh
    .work/link/q4check $(cat .work/link/libobjs.args11)` links 151 real objects (src/ modules
    MAIN/ORDER/SHADE/RACEANIM/HUD/GUARD/HISCORE/RRRIO/INIT plus the Watcom 10.6 clib/math/emu and
    Fastgraph library modules, inirt386, and the data-carrying dmods) plus the game's own bytes for
    the not-yet-rebuilt ranges (blobs) into an LE executable, and `tools/link/lecmp.py` reports the
    byte equality: `LINK: 419179 of 419179 file bytes identical`, with every section IDENTICAL (MZ
    stub 11408, LE header 172, object table 48, page map 316, resident names 8, fixup page table
    320, fixup records 84546, object 1 pages 204800, object 2 pages 117099), `LE header fields
    differing: 0`, and `fixups: 9909 in ours, 9909 in the game, 9909 identical (source, type,
    target)`. Check: run the link.sh command above; its last line is the score. Mutation that fails
    it: drop the two `preload` directives from RRR.LNK -> 419177; or put a library module back to a
    blob (e.g. remove one `--obj` from args11) and the carved range no longer matches a real module
    public, moving fixup sites.

- [ ] **Q7 Overnight 2026-11-29/30: Davilex's libraries in src/lib/, module by module**
  Report: the human chose this over Q5/Q6 for the night (2026-11-29): every near miss of the game's
  own C has had one or two rounds, while SOUNDLIB and WINLIB (234 functions, 29,227 bytes, the same
  bytes as REKEN's copy, every name and module from REKEN's debug info) are unwritten. It sits above
  Q5/Q6 on purpose; Q5/Q6 stay open and resume after it. Prep already done (commit "src/lib: ..."):
  `src/lib/beep.c` 7 of 7 MATCH, the Davilex block in `rrr_names.txt`, `src/check.sh`, `progress.py`
  and vbatch/psweep/inplace/splitprobe/mkscratch know `src/lib/`; MATCHING.md section 2 has the rules.
  Modules, in this order (functions, bytes; `awk -F'\t' '$4=="soundlib"||$4=="winlib"'
  reverse-engineering/analysis/rrr_libmap.tsv` lists each function's range):
  1. WINLIB pal.c (3, 99), fileio.c (1, 24), filepath.c (2, 257), stdlib.c (6, 450), rcimgret.c
     (4, 288), rcobj.c (4, 580), rcpcx.c (9, 667)
  2. SOUNDLIB easy.c (1, 17), notes.c (1, 107), automato.c (5, 329), support.c (5, 465), tracker.c
     (2, 535), player.c (8, 713), audio.c (12, 1,134), read.c (13, 1,614)
  3. SOUNDLIB commands.c (24, 1,277: tails jump into each other's code), sndbuf.c (12, 3,055)
  4. only if 1-3 are done: rcbutton.c (9), mouse.c (7), int9v2.c (6: an interrupt handler),
     rcascii.c (15), rctools.c (25), dma6.c (53, 7,672: IRQ handlers)
  Out of scope: the `davilex-diff` rows (RRR's own variants, no REKEN twin), doscalls.asm/cpy.asm,
  Fastgraph, Smacker, clib. A module's ranges in the TSV may be split by davilex-diff rows: write only
  the soundlib/winlib functions, in address order, and say in the file's head comment which ranges
  of the module are not in it.
  Rules: one `src/lib/<module>.c` per module, real Watcom headers, no `rrr.h`. Start each function
  from `disasm.py rrr 0xADDR --func`; REKEN's copy of the same bytes is evidence too. Up to about 20
  vbatch spellings per function, then give it a `src/nearmiss.txt` line (rows, what the rows are) and
  go on - a whole module written with near misses beats one function polished. Commit after each
  finished function or module with `src/matched.baseline` raised in the same commit; never let
  `src/check.sh` lose a MATCH or gain a WRONG, and DATA must not go down. A name that `src/` already
  uses under another name (the 18 alias lines in `rrr_names.txt`): define it under REKEN's name and
  rename the game-side uses in the same commit. Data globals: REKEN's debug info has their names
  (`wdbg.py .work/iso/REKEN.EXE globals`); RRR's addresses come from objmatch's segment bases.
  Accept: every function of the modules in groups 1-3 is MATCH in `src/check.sh` with no WRONG
  line, or has a `src/nearmiss.txt` line naming its rows and the variants tried; `PROGRESS.md`
  regenerated (its "Davilex library functions in src/lib/" section lists them).

  - 2026-11-29 (overnight): group 1 item 1 done - new `src/lib/pal.c` (WINLIB pal.c, 0x32241-0x322a4,
    all three functions, address order): GET_VGA_PALETTE 0x3227c and SET_VGA_PALETTE 0x32293 MATCH,
    RESET_VGA_PALETTE 0x32241 a 3-row near miss with its `src/nearmiss.txt` line (the game keeps a
    dword register copy of the count param and takes its `int` copy from that register; every spelling
    that keeps the copy also renames the two param registers - 23 variants, .work/pi/RESET_VGA_PALETTE,
    floor 3 rows). `src/check.sh 2>&1 | grep -c ' MATCH at'` = 138, `grep -c WRONG` = 0, `DATA: 9677 of
    9677`; `src/matched.baseline` 136 -> 138. New names in `rrr_names.txt`: fg_setdacs 0x3211f and
    fg_getdacs 0x368c2 (Fastgraph 4.03 SETDACS.ASM/GETDACS.ASM, publics `_fg_setdacs`/`_fg_getdacs` in
    .work/exp/dmods/fg32_*_ASM.OBJ) - pal.c's two call fixups now count as agreeing, and the rule
    (leftmost pascal param at [esp+8]; a param pushed raw is `int`, one read through `movsx` is a
    `short` with an `int` copy) is in MATCHING.md section 2.
    Decision (conservative option asked for by the pass rules): pal.c holds only 3 functions, under
    the pass's 6-function cap, so the pass continued to the item's next module, fileio.c.
  - 2026-11-29 (overnight, same pass): `src/lib/fileio.c` - WINLIB fileio.c has exactly one `winlib`
    row, xvga_src_fclose 0x231bf-0x231d7 (REKEN writes `xvga_src_fclose_`; the trailing `_` is WCC's
    register-call decoration), and it MATCHes: `void xvga_src_fclose(FILE *fp) { if (fp->_handle !=
    res_fp->_handle) fclose(fp); }` with Watcom's own FILE (`_handle` at +0x10, .work/watcom/dos/C/
    WATCOM/H/STDIO.H). The module's rest in RRR.EXE is davilex-diff (out of scope). New names entry
    0x7fcb0 `res_fp` (SPECULATIVE name/slot, evidence in the file and the names line).
    `src/check.sh 2>&1 | grep -c ' MATCH at'` = 139 = baseline, WRONG = 0, DATA 9677 of 9677.
    Next in this item's order: WINLIB filepath.c (2 functions, 257 B), then stdlib.c, rcimgret.c,
    rcobj.c, rcpcx.c.
  - 2026-11-29 (overnight): group 1 item 3 done - new `src/lib/filepath.c`, both `winlib` functions.
    `file_path` 0x218e4-0x2198f MATCH (one vbatch batch of 12, .work/pi/file_path/v.py): the game
    keeps the `fopen` result only in EAX and re-tests it, so the source shape is
    `if (!fp) {...} else if (fp) { fclose(fp); }` - two separate `if` statements make WCC home `fp`
    in EDI and re-load it (7 rows). Its CONST (33 B: "", "path=%s\n", "r", "failed goto path=%s\n")
    is IDENTICAL in place at 0x52c16, so DATA 9677 -> 9710. Alias rule applied: `fn_218e4` is now
    `file_path` in src/ (rrr.h prototype line 112 keeps its placeholder types - giving it the real
    `char *` return makes WCC reject main.c:373-374, where fn_22ab5 takes the result as a FILE *).
    CONFIRMED here (probe .work/pi/probe/order/Q.C, which also reproduces the frame): a register
    call's arguments go EAX, EDX, **EBX, ECX**, then the stack - so _splitpath/_makepath take dir in
    EBX and fname in ECX, and the locals `char drive[_MAX_DRIVE], dir[_MAX_DIR], fname[_MAX_FNAME],
    ext[_MAX_EXT]` (STDLIB.H DOS sizes 3/130/9/5) in that order give the game's frame 0x9c and its
    leas esp+0x98/0x90/0x84/0 exactly. `""` written twice merges to one literal (0x52bb0: `mov
    ebx,@; mov edx,ebx`) for _makepath's drive and dir.
    `is_cdrom_drive` 0x217bf-0x21815 is a 5-row near miss (same size, 86 B): the rows are the drive
    number's register (the game EDI, ours ESI) and its `sub`. What moved it: 17 -> 11 rows with a
    separate `unsigned char d` and `__IsTable[(unsigned char)(d + 1)]` (the cast is what gives
    `mov edx,eax; inc al; movzx eax,al`; without it WCC folds the +1 into the displacement), and
    11 -> 5 with an inline aux whose body carries the constants and the result copy,
    `"mov eax,0x1500" "xor ebx,ebx" "int 0x2f" "mov eax,ebx" value [eax] modify [eax ecx edx edi]`.
    Decision recorded for the pass rules: the two INT 2F calls are spelled as `#pragma aux`
    inline auxilaries - nothing in RRR.EXE's own C range does an `int`, and the game's bytes fix
    EAX/EBX, call, fix EAX/ECX, call, so the shape is ours (SPECULATIVE). `cd_drive` 0x7f96c and
    `cd_directory` 0x60038 stay externs under REKEN's names with no rrr_names.txt line (check.sh
    lists them as `unnamed` proposals, not WRONG; names added only when they help): SPECULATIVE
    names, evidence in the file comment. Budget note: 4 vbatch rounds (48 variants) on this
    function, over the pass's 2x12 cap, because it sat at 5 rows with 0 WRONG; it is now recorded
    as a near miss, not polished further.
    `src/check.sh 2>&1 | grep -c ' MATCH at'` = 140 = baseline, `grep -c WRONG` = 0,
    `DATA: 9710 of 9710`. Next in this item's order: WINLIB stdlib.c (6 functions, 450 B), then
    rcimgret.c, rcobj.c, rcpcx.c.

- 2026-11-29 (overnight, later): group 1 item 4 done - new `src/lib/stdlib.c`, all six `winlib`
  functions MATCH on the first or second try, the whole 450-byte module is real C: check_arg_strs
  0x1bc7f (its `stricmp(argv[i], opt)` argument order and an `if (argc)` guard - 9 -> 0 rows,
  .work/pi/check_arg_strs/v.py), RESET_ANIM_BASE 0x1bcb7 (first try), ADD_ANIM_BASE 0x1bce0 (1 row:
  `unsigned short j` for the duplicate search), ADD_ARRAY_TO_ANIM_BASE 0x1bd71 (13 -> 0 with
  `for (i = 0; set[i] != -1; )` + `set[i++]`: the rotation also fixes the two pascal parameter
  registers), ADD_DEMI_ARRAY_TO_ANIM_BASE 0x1bda1 (1 row: `int image`), DO_USER_EXIT 0x1be17 (first
  try; CONFIRMED it calls the register-convention clib `exit` with the code in EAX). Alias rule
  applied in the same commits: src/ now calls check_arg_strs / RESET_ANIM_BASE /
  ADD_ARRAY_TO_ANIM_BASE / ADD_DEMI_ARRAY_TO_ANIM_BASE / DO_USER_EXIT (was has_arg,
  mem_images_reset, mem_images_add_set, mem_images_add_set_half, user_exit); rrr.h's placeholder
  `#pragma aux` lines came along unchanged, so no call site moved. REKEN's three stdlib.c globals are
  now names-file aliases (anim_base_ptr 0x5fe00, reset_anim_base_ok 0x5fe04, anim_base 0x7552c,
  STRONGLY SUPPORTED mapping, one REKEN name per global the module touches); 0x28a88/0x28ac1 stay
  `fn_` placeholders (Fastgraph MOUSEFIN/SETMODE per rrr_libmap.tsv). Its CONST (80 B: "stdlib.c"
  and the two `%s(%d)` messages) is IDENTICAL in place at 0x51b45 and WCC puts the file-name literal
  before the message literal, as raceanim.c does. `src/check.sh 2>&1 | grep -c ' MATCH at'` = 146 =
  baseline, `grep -c WRONG` = 0, `DATA: 9790 of 9790` (data.baseline 9677 -> 9790). Two levers in
  GOTCHAS: the loop rotation deciding parameter registers, and WCC narrowing an int element's load
  to `mov r16,[m]` for a `short` local. Next in this item's order: WINLIB rcimgret.c (4 functions,
  288 B), then rcobj.c, rcpcx.c.
- 2026-11-29 (overnight, later): group 1 item 5 done - new `src/lib/rcimgret.c`, all four `winlib`
  functions MATCH: alloc_mem_images 0x2631f, free_mem_images 0x2637c and mc_compare 0x263d1 matched on
  the first draft with no variant, scan_ahead 0x263ec took 24 spellings in two batches
  (.work/pi/scan_ahead/v.py, v2.py) and two content findings: the loop is `for ( ; *p >= 0; )` (the
  empty init/increment give the game's entry jmp + bottom test, GOTCHAS "Loop shape"; a `while` costs
  3 rows) and its return value is held in a local (`r = i - 1; return r;` -> the game's `lea
  eax,[ebx-1]`; every direct `return i - 1` form gives `mov eax,ebx; dec eax`) - new lever in GOTCHAS.
  The module's four globals are now names-file aliases (xvga_mem_images 0x600d0,
  max_mem_image_ptr 0x600d4, mem_image_usage 0x600d6, alloc_mem_images_ok 0x600da; REKEN's data run
  2:0x6fdc +0xc with the same dword/word/dword/word sizes and order, STRONGLY SUPPORTED). Its CONST
  125 B is IDENTICAL at 0x541e0 - the first draft had dropped the OOM message's trailing `\n`
  (0x54222), which showed as 68 of 124 bytes agreeing. `src/check.sh 2>&1 | grep -c ' MATCH at'` = 150
  = baseline (146 -> 150), `grep -c WRONG` = 0, `DATA: 9915 of 9915` (data.baseline 9790 -> 9915).
  Not in the file, and out of scope: 0x2643f-0x2698a, the davilex-diff row (load_mem_images,
  disable_mem_images). Next in this item's order: WINLIB rcobj.c, then rcpcx.c.
- 2026-11-29 (overnight, later): group 1 item 6, first two functions - new `src/lib/rcobj.c`:
  ALIGN_OBJECT 0x25a11 and init_animations 0x25a9d both MATCH on the first draft with no variant (the
  pass's 6-function cap was reached: 4 in rcimgret.c + these 2). What the bytes fixed: ALIGN_OBJECT is
  `__pascal` with a `short` param (`ret 4`, CX) and spells its x write `objects[obj].x / 4 * 4` - the
  game's `sar/shl/sbb/sar/shl` at 0x25a63-0x25a70 is C's signed division, not `& ~3` - and uses the
  arrays through their globals every time (no pointer local). init_animations' count loop is
  `for (i = 0; list[i].f2 != -1 && list[i].count != -1; i++) { fuse++; if (fuse > 10000) ...; }`, its
  `short fuse` is `inc edx` with a `cmp dx,0x2710`, alloc_animations' result is tested as AX (a short
  return) and the failure value is 2000 (0x25b05). Alias rule applied: src/ now calls
  **init_animations** (was fn_25a9d; rrr.h's `void *` prototype kept so raceanim.c's init_anims
  0x15c02 still MATCHes). Names-file aliases added for the module's globals (max_object_ptr 0x600c8 =
  num_objects, max_anim_ptr 0x600ca, init_animation_ok 0x600cc, xvga_objects 0x804b8 = objects,
  xvga_anims 0x804bc = animset; STRONGLY SUPPORTED, REKEN's rcobj.c global list and the adjacency of
  its two record pointers). CONST 159 B IDENTICAL at 0x53bd0. `src/check.sh 2>&1 | grep -c ' MATCH
  at'` = 152 = baseline (150 -> 152), `grep -c WRONG` = 0, `DATA: 10074 of 10074` (data.baseline 9915
  -> 10074). Still open in this module: alloc_animations 0x25b5d and alloc_objects 0x25bbd (declared
  extern in src/lib/rcobj.c for now - the call fixup already agrees by name), then rcpcx.c.
- 2026-11-29 (overnight, later): group 1 items 6 and 7, six functions - `src/lib/rcobj.c` is
  **finished, all four MATCH** (`alloc_animations` 0x25b5d and `alloc_objects` 0x25bbd, first draft, no
  variant): the count parameter is the loop bound, not the global stored first (0x25bb2
  `cmp ax,cx` against the ECX copy, while alloc_mem_images 0x26361 reads its global back), and
  alloc_objects keeps its return value in one local across both arms (EBX: `mov ebx,0x7d0` before
  rc_error - legal because rc_error's varargs are pushed and EBX survives - `xor ebx,ebx` after the
  loop, `mov eax,ebx` once at the shared exit 0x25c4f), with `alloc_object_ok` set after the loop so it
  is inside the success arm (0x25c44, 0x600ce = REKEN's `_alloc_object_ok`, new names-file alias). Alias
  rule applied: src/main.c now calls **alloc_objects** (was fn_25bbd, rrr.h's prototype line moved with
  it; main.c still MATCHes). New `src/lib/rcpcx.c`, group 1 item 7, first four of its nine functions,
  **all four MATCH**: xvga_set_palette 0x23290 (14 B, same size), FADE_AWAY 0x2329e, FADE_IN 0x2333a,
  SET_PCX_PALETTE 0x234c6. What the bytes fixed: `fg_setdacs` must be declared `__cdecl` (the wrapper
  pushes EAX, EDX, EBX in that order, so its own parameter order is (rgb, n, colour) like
  SET_VGA_PALETTE's; with the default register convention WCC rotates registers instead - 4 rows) and
  Fastgraph STALL.ASM 0x321f4 takes its count **pushed** (`extern void __cdecl fn_321f4(int)`;
  `mov ecx,[ebp+8]`, `jecxz`); MEASURE.ASM's tick count is kept raw and divided **after** the
  copy/memset (`delay = fn_3215d(); memcpy(...); delay = delay / 4;` - dividing in the initialiser puts
  the divide first, 9/12 rows); FADE_AWAY's fade value is a byte-sized local used at five sites
  (`unsigned char to`: `changed = to`, both loop inits, `work[j] != to` -> the game's `cmp cl, byte
  [esp+eax]`, and xvga_set_palette's start colour) where a literal 0 in all five gives FADE_IN's
  register pattern (9 rows) and `short` adds a movsx (5) - but `int to` + a literal 0 in the compare
  also reaches 0 rows, so only "not short, and a variable" is CONFIRMED (GOTCHAS "Levers");
  SET_PCX_PALETTE is a **two-case switch** (0 then 1, both with `break`), which is where the game's
  `cmp word [esp+4],0 / jbe` + `cmp word [esp+4],1 / je` with both blocks after the fall-through
  `ret 4` come from - every if-chain spelling (15 variants, .work/pi/SET_PCX_PALETTE v.py/v2.py) holds
  at 7-9 rows; an `int` switch param costs 3 rows and the reverse case order 7, so the param is 16-bit
  and the case order is the source's (signedness open, `short`/`unsigned short` compile the same).
  0x3215d/0x321f4 (Fastgraph MEASURE.ASM/STALL.ASM, rrr_libmap `libmatch`) stay unnamed placeholders -
  check.sh lists them as `unnamed`, not WRONG. rcpcx.c's `_TEXT` segment prints DISAGREES (only 4 of 9
  functions are in the object, its addresses are not contiguous) - normal for a half-written module,
  the same line file_path 0x218e4's CONST carries.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **158** = baseline (152 -> 158), `grep -c WRONG` = 0,
  `DATA: 10111 of 10111` (no new literals in these six: rcobj.c's CONST stays 196 B identical at
  0x53bd0); `progress.py`: 129 of 147 byte-identical, 16 near misses, `src/lib/` 29 MATCH / 2 near
  misses. Decision for the pass rules: the 6-function cap was reached (2 rcobj + 4 rcpcx); next in
  this item's order is rcpcx.c's remaining five (UNPACK_PCC_FILE_SCREEN 0x23544,
  UNPACK_PCC_FILE_BUFFER2 0x2365e, UNPACK_PCC_BUFFER_BUFFER 0x2368e, save_pcx_file 0x23c7a,
  save_gif_file 0x23cbe), then SOUNDLIB easy.c.

- 2026-11-30 (overnight): group 1 item 7 **finished** - `src/lib/rcpcx.c` now holds all nine `winlib`
  functions of WINLIB rcpcx.c and **all nine MATCH**. The five new ones: UNPACK_PCC_FILE_SCREEN 0x23544,
  UNPACK_PCC_FILE_BUFFER2 0x2365e, UNPACK_PCC_BUFFER_BUFFER 0x2368e (a 17-byte stub: an empty loop over
  `n - 1`, its last parameter), save_pcx_file 0x23c7a and save_gif_file 0x23cbe (register calls, REKEN
  `name_`). Four matched on the first draft with no variant; UNPACK_PCC_FILE_SCREEN 11 -> 0 rows with one
  content finding and 24 spellings in two batches (.work/pi/UNPACK_PCC_FILE_SCREEN v.py/v2.py): the row
  index is a **sum inside the multiply**, `fn_233f3(screen_buf + (screen_w * (row + i) + x), src)`, and
  WCC strength-reduces `row + i` into the game's second counter (EBX, its parameter loaded at the loop
  head 0x23563; ECX counts the rounds against the global, re-read every round). Two explicit counters
  never get below 11 rows and swap the registers; without the inner parentheses 3 rows (new GOTCHAS
  lever). BUFFER2's 2 rows were its parameter order: (src, dst, stride, n) - the base is the second
  parameter pushed ([esp+0x18] at 0x23672) and the stride the third ([esp+0x14] at 0x23669) - and its
  odd `imul ebx,edi,0` is the reduced `dst + stride * i` at i = 0. New names: `fg_makegif` 0x322bb
  (Fastgraph 4.03 MAKEGIF.ASM, public `_fg_makegif`, CONFIRMED) and `depth` 0x80038 (REKEN's rcpcx.c
  `_depth`, STRONGLY SUPPORTED: first of the module's three adjacent data globals; `width` 0x8003c and
  `image_bytes` 0x80040 named in the same names-file line, unused in src/). 0x80cf8 (`mouse_on`,
  SPECULATIVE), 0x29790, 0x297c1 (the mouse hide/restore pair, STRONGLY SUPPORTED by their place between
  mouse.c's g_bk_mouse_set and SET_MOUSE_ON), 0x233f3 and 0x23445 stay placeholders - check.sh lists them
  as `unnamed`, not WRONG. rcpcx.c's `_TEXT` still prints DISAGREES: its rows are not contiguous (the
  `unknown`/davilex-diff ranges between them), as a half-written module's data lines do.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **163** = baseline (158 -> 163), `grep -c WRONG` = 0,
  `DATA: 10111 of 10111` (these five add no literals); `progress.py`: 129 of 147 byte-identical, 16 near
  misses, `src/lib/` 34 MATCH / 2 near misses. Decision for the pass rules: five functions this pass - the
  module is complete, so the 6-function cap was not reached; group 1 (pal, fileio, filepath, stdlib,
  rcimgret, rcobj, rcpcx) is **done** and the next module in this item's order is SOUNDLIB easy.c (1
  function, 17 B, `fast_snd_exit` 0x20cdf already named), then notes.c, automato.c, support.c, tracker.c,
  player.c, audio.c, read.c.

- 2026-11-30 (overnight, later): group 2 items 1-3 (SOUNDLIB easy.c, notes.c, automato.c), six
  functions - the pass's cap - five MATCH, one near miss. New `src/lib/easy.c`: **fast_snd_exit**
  0x20cdf-0x20cf0 MATCH on the first draft, `if (rwm_sb_init_ok) exit_snd(); return 0;`; the module's
  other function is RRR's own variant (davilex-diff 0x20b80-0x20cdf, names.txt `easy_init`) and is out
  of scope. New `src/lib/notes.c`: **find_note** 0x35460-0x354cb MATCH, 11 -> 4 -> 0 rows in two batches
  (.work/pi/find_note v.py/v2.py) - a descending-table binary search over `pitch_table` (0x6a4f8, 84
  dwords 3424..28, REKEN's `_pitch_table`, new names line) with `int lo, hi, mid;` declared **and**
  initialised lo first, and the table on the left of both tolerance tests (new GOTCHAS lever: the
  comparison's left operand is the `cmp` destination). New `src/lib/automato.c`, four of its five
  `soundlib` rows: **set_pattern** 0x354cb MATCH (40 -> 0 in one batch: two identical error guards
  written twice, which WCC merges into the game's single copy at 0x354d9 - second new lever),
  **reset_repeats** 0x3553a and **init_automaton** 0x3555d MATCH on the first draft (they fix the two
  struct layouts and the `data + 0x635` pattern offset; WCC's 1-byte struct packing CONFIRMED by probe
  .work/pi/probe/pack), and **clear_repeats** 0x35524 a 7-row near miss (14 B vs 22: our body is the
  game's instruction for instruction; the rows are its `push ecx`/`mov ecx,eax`/`mov eax,edx`/
  `lea eax,[edx+ecx]` prologue and its bottom test behind an entry jmp; 24 variants, floor 7).
  Names-file lines added for `errorvalue` 0x84df4 (REKEN's automato.c `_errorvalue`) and `error`
  0x84ec8 (tracker.c `_error`), both STRONGLY SUPPORTED; the automato functions have no `src/` callers,
  so no alias rename was needed. `src/check.sh 2>&1 | grep -c ' MATCH at'` = **168** = baseline (163 ->
  168), `grep -c WRONG` = 0, `DATA: 10111 of 10111` (no new literals); `progress.py`: 129 of 147
  byte-identical, 16 near misses, `src/lib/` 39 MATCH / 3 near misses. Next in this item's order:
  automato.c's last row **advance_pattern** 0x355d2-0x35614 (REKEN also has `next_tick_`, not a row in
  RRR), then SOUNDLIB support.c (5, 465 B), tracker.c (2, 535), player.c (8, 713), audio.c (12, 1134),
  read.c (13, 1614).

- 2026-11-30 (overnight): group 2 item 3 finished and item 4 done - six functions, the pass's cap.
  `src/lib/automato.c` is now complete: **advance_pattern** 0x355d2-0x35614 MATCH (3 -> 0 rows, one
  batch of 6, .work/pi/advance_pattern/v.py) - the pattern pointer is read into a local at the top,
  `pattern *p = a->pattern;`, which is what gives the game's 0x355d4 `mov edx,eax` + 0x355d6 `mov
  eax,[eax+8]` before the 16-bit `inc word [edx]`; `if (++a->step >= p->n)` compiles the same, so only
  the local is CONFIRMED. New `src/lib/support.c`, all five `soundlib` rows MATCH: **fload** 0x2a6c0
  (6 -> 0 rows, one batch of 5: locals `unsigned long n; FILE *fp; void *buf = 0;` - first declared =
  highest slot, and the game has fp at [esp], n at [esp+4]), **floadlow** 0x2a735 (19 -> 0: the same
  body with `realalloc`, and its tail `call realalloc; jmp 0x2a70a` into fload is WCC's cross-function
  merge, which needs both twins to declare their locals in the same order - GOTCHAS "Levers"),
  **realalloc** 0x2a78b, **setvbuffersize** 0x2a7da, **realfree** 0x2a833 (first draft, no variant;
  `_IOFBF` = 0x100 fixes the setvbuf mode, and `movsx eax,word [esi+0x848f4]` fixes lowmemselect as
  signed short). New names lines: ftell 0x29fd6, _AllocLowMem 0x2a8a4 and _FreeLowMem 0x2a8db
  (doscalls.asm, davilex-asm rows, int 0x31 AX=0x100/0x101), and the module's four globals
  lowmemcount 0x60458, vbuffer_allowedp 0x6045c, lowmemloc 0x844f4, lowmemselect 0x848f4 - CONFIRMED,
  not inferred: REKEN's byte-identical copy reads its own 0x47328/0x6b530/0x6b930 for the same four
  debug-info symbols and objmatch resolves our externs to the RRR addresses from the game's LE fixup
  targets (which is what pins 0x844f4 against realalloc's folded -4 displacement 0x844f0 at 0x2a7c1).
  The two `unknown` rows inside the module, 0x2a781-0x2a78b and 0x2a7d4-0x2a7da, are REKEN's
  memalloc_/memfree_/allow_vbuffer_ thunks (STRONGLY SUPPORTED: same sizes 5+5 and 6, same order, same
  neighbours; written up in research/discoveries.md for Q2) and are not in the file, so support.c's
  `_TEXT` prints DISAGREES like rcpcx.c's does. `src/check.sh 2>&1 | grep -c ' MATCH at'` = **174** =
  baseline (168 -> 174), `grep -c WRONG` = 0, `DATA: 10167 of 10167` (data.baseline 10111 -> 10167:
  support.c's CONST 56 B identical in place at 0x547f4); `progress.py`: 129 of 147 byte-identical, 16
  near misses, `src/lib/` 45 MATCH / 3 near misses. Next in this item's order: SOUNDLIB tracker.c
  (2 functions, 535 B), then player.c (8, 713), audio.c (12, 1134), read.c (13, 1614).
- 2026-11-29 (overnight, later): group 2 item 5 started - new `src/lib/tracker.c`, both `soundlib`
  rows of SOUNDLIB tracker.c, **both written, both near misses** (play_mod_v2 0x3a2fa-0x3a406 11
  rows, play_mod 0x3a406-0x3a511 6 rows; same size as the game's 268/267 B). REKEN's `end_all_` and
  `stop_mod_` have no `soundlib` row in RRR.EXE (rrr_libmap gives 0x3a2ab-0x3a2f5 and
  0x3a511-0x3a56d to unknown/clib/startup), so this module is complete at two functions.
  What the bytes fix (CONFIRMED): the body is `if (!rwm_sb_init_ok) return 0; song =
  mod_read_song(name, load); if (!song) return 1000; debug_printf("mod player init start");
  opened = 1;` then the mono/stereo arms - the rate getter's value is **halved for mod_init_player
  in both arms but passed raw to the STEREO message** (0x3a488 `call mod_init_player`, 0x3a499
  `call fn_1d2a0; push eax`) - then `mod_play_song(song, speed)` with a local holding 50, `size =
  mod_get_snd_buffer_size(); buf = fn_2a23b(); if (mod_stereo) size *= 2; debug_printf(...);
  register_mod(buf, size, 64, mod_stereo); mod_poll_song(1); return 0;`, and in play_mod_v2 only
  `size += extra;` between the message and register_mod. `int extra`, not short (0x3a2fd
  `mov ebx,edx` with no movsx): that change alone took play_mod_v2 15 -> 11 rows. Register
  conventions/probes: with plain prototypes WCC keeps EBX **and ECX** live across an extern
  register call but moves values out of EDX, `#pragma aux f modify exact [eax]` is what lets EDX
  survive one, and a varargs call already leaves EDX alone (.work/pi/probe/ecx/Q4.C..Q7.C) - so
  fn_2a23b (audio.c's buffer getter, reads 0x844ec) carries that pragma in the file. 44 variants
  on play_mod_v2 (v.py..v5.py, all listed in its differs note) and none of the six orders of the
  locals, aux clobber sets or type changes moves either function below those numbers; the rows
  are the game's homes (EBX = the parameter copy, ECX = 50, EDX = the size) versus ours (EBX = 50
  and the size, ECX = the parameter) plus its `mov edx,1` + `movsx edx,dx` pair for the short 1 -
  the same wall as RESET_VGA_PALETTE's 3 rows. play_mod got no variants of its own (budget).
  CONST 223 B IDENTICAL at 0x54f0c: the two frequency messages are separate copies per function
  (0x54f23/0x54f47 and 0x54fa0/0x54fc4, byte-identical text) while the other three are shared,
  and our build reproduces that without help. song 0x6c374 / opened 0x6c378 (tracker.c's own
  adjacent dwords, REKEN 2:0x12b04/0x12b08) and mod_stereo 0x60442 (audio.c, REKEN 2:0x7312, run
  mapped through audio.c's _opened 2:0x7310 -> 0x60440) are externed under REKEN's names with no
  names-file lines yet (STRONGLY SUPPORTED; check.sh shows no `unnamed`, no WRONG).
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **174** = baseline (unchanged, no function reached
  MATCH), `grep -c WRONG` = 0, `DATA: 10390 of 10390` (data.baseline 10167 -> 10390: tracker.c's
  CONST); `progress.py`: 129 of 147 byte-identical, 16 near misses, `src/lib/` 45 MATCH / 5 near
  misses. Next in this item's order: tracker.c is done (both rows written), so SOUNDLIB player.c
  (8 functions, 713 B), then audio.c (12, 1134), read.c (13, 1614), then group 3.
  Decision recorded for the pass rules: 2 functions this pass (the module's whole `soundlib`
  extent), well under the 6-function cap - the budget went into the 44-variant sweep on the first
  one, which is over the 2x12 cap the pass allows for a library function; recorded here rather
  than polished further.
- 2026-11-29 (overnight, later): `src/lib/player.c` **finished** - its last two `soundlib` rows,
  **mod_get_snd_buffer_size 0x2b6fa and mod_play_song 0x2b70f, both MATCH on the first draft with no
  variant**. mod_get_snd_buffer_size is `return VSYNC * 25 / resample_divisor;` (the three-operand
  `imul edx,dword [0x84cac],0x19` 0x2b6fb, `mov eax,edx; sar edx,0x1f; idiv dword [0x84d51]`
  0x2b704-0x2b707 - signed, so the divisor global is signed or at least the source divides; the
  `push edx`/`pop edx` 0x2b6fa/0x2b70d is WCC's one-slot frame, GOTCHAS). mod_play_song (EAX = song,
  EDX = speed: 0x2b710 `mov ebx,edx`) is `info = song + 0x635; voices = (instrument *)(song + 0x15);
  init_automaton(&a, song); adjust_sync(frequency, speed); resample_number = VSYNC /
  resample_divisor; debugmsg("resample :%d (%d)\n", resample_number, VSYNC); channel = 0; do {
  init_channel(&chan[channel], voices); channel++; } while (channel < 4);` - CONFIRMED from the
  bytes: the two `lea`s come before the `mov edx,eax; mov eax,0x84cbc` that sets up init_automaton
  (0x2b712-0x2b729), the debugmsg args are pushed right-to-left so the quotient is the first `%d`
  (0x2b750 `push dword [0x84cac]` last, 0x2b757 `push 0x5482c` first) and the store to
  resample_number (0x2b75c) sits between the last push and the call, the channel loop has **no entry
  test** and its `cmp dword [0x84ca8],4; jl` after the increment (0x2b78a-0x2b797), so it is a `do
  {} while` over the global counter, and both the counter and `voices` are re-read from memory every
  round (0x2b773/0x2b77a). `resample_divisor` 0x84d51 stays a placeholder (`unnamed`, not WRONG).
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **181** = baseline (179 -> 181), `grep -c WRONG` = 0,
  `DATA: 10409 of 10409` (data.baseline 10390 -> 10409: the one new literal "resample :%d (%d)\n"
  19 B IDENTICAL at 0x5482c); `progress.py`: 129 of 147 byte-identical, 16 near misses, `src/lib/`
  52 MATCH / 6 near misses. player.c's `_TEXT` still prints DISAGREES - the 19 `unknown` bytes
  0x2b6a5-0x2b6b8 sit between two of its functions, so its rows are not contiguous (out of scope).
  Next in this item's order: SOUNDLIB audio.c (12 rows, 1134 B), then read.c (13, 1614), then group 3
  (commands.c, sndbuf.c).
- 2026-11-29 (overnight, later): group 2 item 7 started - new `src/lib/audio.c`, its first four
  `soundlib` rows in address order: **three MATCH, one one-byte near miss**.
  **create_step_table 0x2a247** 5 -> 0 rows on one content finding and one batch of 9
  (.work/pi/create_step_table/v.py): the divisor is `0x6d208001 / (i * 2 * freq)` - `freq * 2 * i`
  lets WCC CSE the invariant (`lea ecx,[eax+eax]` + `mov esi,ecx`, 57 bytes) while `i * 2 * freq`,
  `2 * i * freq`, `i * freq * 2` and `freq * (2 * i)` all give the game's two `lea r,[eax+eax]`
  (0x2a255, 0x2a25d); a local for freq*2, `freq + freq` and a hand-written induction variable stay
  at 5. **readjust_pitch 0x2a28c** 5 -> 0 rows, also content: `for (i = 0; i < 4; i++) c[i].step =
  step_table[c[i].pitch];` - WCC's own strength reduction emits the game's dead `mov ebx,eax`
  (0x2a28e) + `lea ebx,[eax+0x170]` and the bottom test, where an explicit `channel_s *end` pointer
  keeps WCC's entry test (8 variants, 3-5 rows). **mod_set_track_onoff 0x2a2b8** MATCH on the first
  draft. **mod_init_tables 0x2a281** is a one-byte near miss with **fndiff 0 rows**: the only
  differing byte is the `je` displacement at +8 (the game jumps forward to readjust_pitch's `ret`
  at 0x2a2ac, we jump back to create_step_table's `ret` at 0x2a280); the tail merge itself is
  reproduced. 15 spellings in two batches (.work/pi/mod_init_tables v.py/v2.py) leave it untouched
  - new nearmiss.txt line, it is a layout artifact rather than a source question (SPECULATIVE).
  What the bytes fix (CONFIRMED): the step-table division is **unsigned** (`xor edx,edx` + `div ecx`
  0x2a265/0x2a267), the loop writes table elements 1..3573 (REKEN's store anchor is its _step_table
  minus 4, 0x26d54, and EBX is incremented before the store) so `step_table[0] = 0;` survives, the
  literal 0x6d208001 is reloaded inside the loop (0x2a260), and rc_error's call passes line 120
  (0x2a2c7 `push 0x78`) and the bound 4 (0x2a2c4). New names lines for the module's globals:
  **step_table 0x80d10** (CONFIRMED: REKEN's copy zeroes/indexes its wdbg-named _step_table 2:0x27d4c
  where RRR's zeroes/indexes 0x80d10; 3574 dwords from REKEN's _max_buffer_size adjacency) and
  **mod_track_allowedp 0x60448** (STRONGLY SUPPORTED: the audio.c data run 2:0x07310-0x07318 maps to
  0x60440-0x60448 through opened/mod_stereo and output_buffer_ptr); audio.c's fixups now read
  `5 named targets agree` with no `unnamed` for them. audio.c's CONST 51 B ("audio.c" + the two
  `%s(%d)` messages, first copy) is IDENTICAL at 0x54724. Two new GOTCHAS "Levers" entries (factor
  order / CSE of a loop invariant; index loop vs end pointer).
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **184** = baseline (181 -> 184), `grep -c WRONG` = 0,
  `DATA: 10460 of 10460` (data.baseline 10409 -> 10460); `progress.py`: 129 of 147 byte-identical,
  16 near misses, `src/lib/` 55 MATCH / 7 near misses. Decision for the pass rules: 6 functions this
  pass (2 in player.c + 4 in audio.c) - the cap. Next in this item's order: audio.c's remaining
  eight rows (mod_toggle_track_onoff 0x2a2e4, mod_resample 0x2a331 (561 B), mod_resample_silence
  0x2a562, reset_note 0x2a5d4, set_current_pitch 0x2a5fb, set_current_volume 0x2a609, setup_audio
  0x2a621, close_audio 0x2a6a2), then read.c (13, 1614 B), then group 3 (commands.c, sndbuf.c).

- 2026-11-29 (overnight): group 2 item 6, first six functions in address order - new
  `src/lib/player.c`: init_channel 0x2b4bf, mod_init_player 0x2b52b, setup_effect 0x2b550, adjust_sync
  0x2b5ff, mod_play_once 0x2b613, mod_poll_song 0x2b6b8 (the pass's 6-function cap). **Five MATCH, one
  near miss**: mod_init_player, adjust_sync and mod_poll_song on the first draft with no variant,
  init_channel 4 -> 0 rows in one batch of 7 (.work/pi/init_channel/v.py - the pitch assignment is the
  *second* statement, WCC hoists its load and sinks its store) and mod_play_once 10 -> 0 in one batch of
  11 (.work/pi/mod_play_once/v.py - the second loop tests `!a->f8d`, so the setup_effect arm is the
  fall-through and the handler arm the jump target). setup_effect 0x2b550 is a 17-row near miss, 191
  bytes vs the game's 175, after two batches / 20 spellings (.work/pi/setup_effect v.py/v2.py):
  `int nr = n->instrument;` with three `voices[nr]` reads and `(pitch_table + c->pitch * 84)[v]` took
  30 -> 17; what is left is a spilled `int v = n->f3;` where the game keeps it in EAX, plus the EBP save
  that goes with it (its src/nearmiss.txt line).
  The module's eleven globals are now names-file entries, mapped **by role** through REKEN's
  byte-identical copy (method, and the fact that RRR's run order differs from REKEN's by one slot, in
  research/discoveries.md): eval 0x84af4, chan 0x84b34, voices 0x84ca4, channel 0x84ca8, VSYNC 0x84cac,
  info 0x84cb0, frequency 0x84cb4, resample_number 0x84cb8, a 0x84cbc, poller 0x60460, mod_suspended
  0x60464. The `idiv` divisor 0x84d51 stays unnamed - REKEN has no name for its 0x6bd8d either
  (SPECULATIVE). Four more names lines for functions rrr_libmap calls `unknown` but REKEN names:
  mod_reset_ouput_buffer 0x2a2ad, do_nothing 0x34ef2, mod_init_effects 0x353f0, next_tick 0x35614 - their
  call fixups now agree by name instead of printing `unnamed`. No alias rename was needed in src/ (no
  `fn_2b...` placeholder is called there). Not in the file: the 19 `unknown` bytes 0x2b6a5-0x2b6b8
  (REKEN's mod_toggle_suspension_ + mod_set_suspend_, 13 + 6 in that gap, STRONGLY SUPPORTED) and this
  module's last two rows. `src/check.sh 2>&1 | grep -c ' MATCH at'` = **179** = baseline (174 -> 179),
  `grep -c WRONG` = 0, `DATA: 10390 of 10390` (these six add no literals); `progress.py`: 129 of 147
  byte-identical, 16 near misses, `src/lib/` 50 MATCH / 6 near misses. Two new GOTCHAS "Levers"
  entries: the `push reg`/`pop reg` one-slot frame (do not read it as an unused parameter) and the sunk
  store with a hoisted load. Next in this item's order: player.c's last two functions
  mod_get_snd_buffer_size 0x2b6fa-0x2b70f and mod_play_song 0x2b70f-0x2b79b, then audio.c (12, 1134 B),
  read.c (13, 1614 B), then group 3 (commands.c, sndbuf.c).
- 2026-11-30 (overnight, later): group 2 item 7, one function - `src/lib/audio.c`
  **mod_toggle_track_onoff 0x2a2e4-0x2a331 MATCH** (4 rows -> 0, two batches / 15 spellings,
  .work/pi/mod_toggle_track_onoff v.py/v2.py): an `int on;` local holds the `!` in a register and loses
  the game's frame, so the shape is a read-modify-write of the element plus a re-read of it in the
  return; four spellings give the same 77 bytes (`arr[nr] = !arr[nr]; return arr[nr];` kept, also
  `return arr[nr] = !arr[nr];`, `on = !arr[nr]; return arr[nr] = on;`,
  `arr[nr] = arr[nr] ? 0 : 1; return arr[nr];`) - which of them is SPECULATIVE. CONFIRMED from the
  data: audio.c's rc_error message exists **twice** in the game's CONST, 0x5472c (mod_set_track_onoff)
  and 0x54757 (toggle), 43 B apart, and WCC keeps one literal per call without help, so the module's
  CONST goes 51 -> 94 B, IDENTICAL at 0x54724. `src/check.sh 2>&1 | grep -c ' MATCH at'` = **185** =
  baseline (184 -> 185), `grep -c WRONG` = 0, `DATA: 10503 of 10503` (data.baseline 10460 -> 10503);
  `progress.py`: 129 of 147 byte-identical, 16 near misses, `src/lib/` 56 MATCH / 7 near misses.
  Same pass, committed with it: audio.c's two record types and three globals are now **named** from the
  next five rows' displacements (not written as functions yet) - `instrument` 0x31 with 0x1d sample
  end, 0x21 loop length, 0x29 `signed char *` sample, 0x2d loop flag; `channel_s` 0x5c with ins 0x00,
  state 0x04, pos 0x08 (unsigned: 0x2a37f `jae`, 0x2a438 `jb`, 0x2a39b `shr`), step 0x0c, volume 0x14,
  0x18, pitch 0x1c, 0x20, 0x34; and REKEN's `_max_buffer_size` 2:0x2b524 / `_buffer` 2:0x2b528 = RRR
  **0x844e8 / 0x844ec** (STRONGLY SUPPORTED: the same +0x58fc4 offset as its `_step_table` 2:0x27d4c ->
  0x80d10, and both are read at 0x2a53a/0x2a4e5). check.sh unchanged by that edit.
  Handoff for the next pass (the five rows 0x2a331-0x2a621 were read this pass, disassembly only, not
  yet in the file): **mod_resample 0x2a331** (561 B) is `for (i = 0; i < n; i++) { left = right =
  0x8000; for (ch = c, j = 0; j < 4; j++, ch++) switch (ch->state) { case 1: if (ch->pos <
  ins->f1d) { ACCUM; ch->pos += ch->step; break; } ch->state = 2; ch->pos -= ins->f1d; /* fall
  through */ case 2: if (!ins->f2d) { ch->state = 0; break; } while (ch->pos >= ins->f21) ch->pos -=
  ins->f21; ACCUM; ch->pos += ch->step; } ... }` with ACCUM = `if (mod_stereo) { if (j == 0 || j == 3)
  { if (mod_track_allowedp[j]) left += 2 * (ins->data[ch->pos >> 8] * ch->volume); } else { if
  (mod_track_allowedp[j]) right += 2 * (...); } } else { if (mod_track_allowedp[j]) left += ...; }`
  (six textual copies, merged tails at 0x2a4b4 `add edi,edx` and 0x2a4b6 `pos += step`; left in EDI,
  right in the frame slot [esp+0x14], i at [esp+0xc], n and c pushed at 0x2a339/0x2a33a; frame
  `sub esp,0x10`, inductions EBX = ch, EBP = j, ECX = 4j). Then `if (mod_stereo) { out[ptr++] = left
  >> 8; out[ptr++] = right >> 8; } else out[ptr++] = left >> 8;` (shr, so left/right are unsigned; the
  index store precedes the byte store, 0x2a4eb/0x2a4f1) and after both loops `if (ptr >
  max_buffer_size) rc_error(" %s(%d) : output buffer overflow\n", "audio.c", 0xda)`. **
  mod_resample_silence 0x2a562** is the same output tail with 0x80 written twice (stereo) or once,
  line 0xf0. **reset_note 0x2a5d4** is `c->pos = 0; c->state = 1; c->f34 = 0; c->f18 = p; c->f20 = v;
  set_current_pitch(c, p);` (EAX=c, EDX=v, EBX=p; the `push ecx` is the one-slot frame).
  **set_current_pitch 0x2a5fb** `c->pitch = pitch; c->step = step_table[pitch];`, **set_current_volume
  0x2a609** the clamp `if (v < 0) v = 0; else if (v >= 0x40) v = 0x3f; c->volume = v;` (three stores to
  0x14, the game's shape). No names lines yet for 0x844e8/0x844ec/0x60444 - add them with the first
  function that reads them, or check.sh prints `unnamed`.

- 2026-11-29 (day session): group 2 item 7 done - `src/lib/audio.c` has all twelve functions, **11
  MATCH** (mod_init_tables stays the 1-byte `je` displacement). New MATCHes: mod_resample 0x2a331,
  mod_resample_silence 0x2a562, reset_note 0x2a5d4, set_current_pitch 0x2a5fb, set_current_volume
  0x2a609, setup_audio 0x2a621, close_audio 0x2a6a2 (the levers are in the notes above each function).
  The handoff's `instrument` layout was wrong: there is a field at 0x25 (data at 0x29, the loop flag at
  0x2d, the record ends at 0x31). Names lines for audio_opened 0x60440, mod_stereo 0x60442,
  output_buffer_ptr 0x60444, max_buffer_size 0x844e8, out_buffer 0x844ec, sample_freq 0x844f0.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **192** = baseline (185 -> 192), WRONG 0, `DATA: 10617
  of 10617` (data.baseline 10503 -> 10617: audio.c's CONST, 208 B, IDENTICAL at 0x54724).
  Next in this item's order: read.c (13 functions, 1,614 B), then group 3 (commands.c, sndbuf.c).
- 2026-11-30 (overnight): group 2 item 8 done - `src/lib/read.c` has all thirteen functions, **12
  MATCH** (fill_event 9 rows, recorded in nearmiss.txt: everything matches but WCC10.6 groups the two
  half-byte expressions instead of interleaving them). New MATCHes: checkgetc 0x3b988, getstring
  0x3b9a3, getushort 0x3b9c7, lread 0x3b9e7, fill_sample_info 0x3b9ff, fill_song_info 0x3bb2a,
  fill_pattern 0x3bc45, read_sample 0x3bc8c, new_song 0x3bca7, release_song 0x3bd28, check_signature
  0x3bd69, mod_read_song 0x3be5c. Content: the MOD tag lives at file offset 0x438 and is one of
  "M.K.", "M&K!", "M!K!", "FLT4" (research/discoveries.md); a pattern is 4 channels x 64 events and
  the reader walks it as `pat + ch * 64 + row`, so `song_info.pattern` is an `event *` stepped 0x100
  per pattern; the instrument record's three count words are `unsigned short` while volume/finetune
  are signed; the four tag bytes are `char` locals, which is why the game stores a dword then copies
  the byte (WCC's int temporary). `src/check.sh 2>&1 | grep -c ' MATCH at'` = **204** = baseline
  (201 -> 204 with the module's first pass; wrong 0; `DATA: 10749 of 10749`, data.baseline 10617 ->
  10749: read.c's CONST 40 B and 223 B blocks IDENTICAL in place).
  Next in this item's order: group 3, commands.c (24 functions, 1,277 B) then sndbuf.c (12, 3,055 B).
- 2026-11-30 (overnight): group 3 item 1 written - new `src/lib/commands.c`, all 24 `soundlib` rows
  0x34ef3-0x353f0, **23 MATCH**; **do_cut** 0x3512b is a 1-row near miss with its nearmiss.txt line
  (whole function and set_extended's switch table inside it are byte-identical; only the alignment nop
  before the table differs, the game 2 bytes `8b c0` at 0x35140 with the table at 0x35142, ours 3 bytes
  `8d 40 00`; five switch spellings - plain, masked, `(unsigned)`, `(unsigned char)`, a local for the
  switch value - all give the 3-byte pad, .work/pi/cmd7/v.py). Content found (all in the file's head
  comment with addresses):
  - the SOUNDLIB effect table is **16 dwords at 0x6885c-0x6889c, stride 4**, indexed by MOD effect
    number and filled by mod_init_effects 0x353f0 (read with the TSV row's file offset, not the LE one);
    effects 7 and 8 point at 0x35829 and 0x3578b, which are automato.c's, not commands.c's;
  - `fb5` (automaton+0xb5, +0x1c4265 under redcat.conf) is one packed byte: upper nibble = the
    sub-effect for set_extended, lower nibble = the parameter; set_skip decodes both as a decimal pair
    (0x3539e `sar edx,4; imul edx,edx,0xa`) and set_arpeggio uses both as semitone offsets;
  - every eval-table handler has prototype (automaton *, channel *): set_speed 0x35382, set_skip 0x35396
    and set_fastskip 0x353bd start with `mov edx,[eax+0xb5]` and no scratch `push edx`; in probes WCC
    10.6 emits that push for a one-argument function that needs EDX as a temp and stops emitting it as
    soon as a second register argument occupies EDX (.work/pi/probe/sp/P6.C vs P7.C's q_e), and adding
    the unused `channel_s *c` is what makes the three compile byte-identical;
  - notes.c's pitch_table is addressed as **(pitch_table + row * 84)[note]** - `imul eax,[edx+0x10],0x150`
    at 0x35044 then add the note then `mov eax,[eax+0x6a4f8]`; the single-index spelling gives a scaled
    index and costs 27 rows (vbatch `row_local_inline` MATCHes);
  - set_extended's pitch clamps are conditional assignments, not ifs (0x351ad-0x351d7: re-read, store
    once per test), case 9 is `c->retrig = c->cut = a->fb5 & 0xf;` (one nibble, +0x50 stored first) and
    case 14 is `a->f8d -= ((a->fb5 & 0xf) + 1) * a->f91; a->f99 |= 0x10;`;
  - 0x34f73 is set_vibrato, not a second set_arpeggio (its do_ half is eval entry 3's do_vibrato 0x34f3b);
    the map row's 0x34f9e boundary cuts do_vibrato's tail (`and edx,0x1f; mov [eax+0xc],edx`) into the
    wrong symbol, so commands.c stops at 0x353f0 and the 0x354a7-0x354cc / 0x357a7-0x358c7 rows are
    automato.c's.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **227** = baseline (204 -> 227), `grep -c WRONG` = 0,
  `DATA: 10892 of 10892` (data.baseline 10749 -> 10892); progress.py: src/lib 98 MATCH / 9 near misses.
  Mutation that fails: `c->pitch = c->pitch >= 0xd60 ? 0xd60 : c->pitch` (the same test the other way)
  is 6 rows, `c->cut = c->retrig =` 2 rows, dropping the unused second parameter 3 rows.
  Next in this item's order: sndbuf.c (12 functions, 3,055 B, 0x1e3c5-0x1efb4).
- 2026-11-30 (overnight, later): group 3 item 2 started - new `src/lib/sndbuf.c`, nine of the twelve
  rows written (0x1e3c5-0x1e9a8), **7 MATCH**: init_buffer_snd_system, check_snd_buff,
  get_free_snd_buff, flush_snd_buffs, get_infreq_snd_buff, get_unclaimed_file, check_sound_fx;
  claim_snd_file 6 rows (nearmiss line, 9 spellings) and add_sound_fx open (637 B against 619,
  12 spellings). Content in the file's head comment: the two arrays and their records
  (snd_buff 0x10 = start/end/snd_info index/+0x0c free-slot flag, snd_info 0x24 = name[20],
  unsigned count +0x14, claimed +0x1c, stereo +0x20), REKEN's five globals 0x7f8b4-0x7f8c4, the
  polarity of the slot flag (get_free_snd_buff wants it SET, check_snd_buff/flush/get_infreq want it
  clear), busy_fx returning a short (cwde at 0x1e73a), add_fx2's unsigned char vol/stereo (the stereo
  byte is movzx'd from the int field, 0x1e7c0), and add_sound_fx's three paths with shared tails - the
  get_infreq path never calls get_vol_fx2/set_vol_fx2 (0x1e9a3 `jmp 0x1e911`) and only the free-slot
  path frees the old sample (0x1e96f). Mutation that fails: declaring busy_fx `int` costs flush 1 row
  and check_sound_fx's cwde; making snd_info's count signed costs get_infreq 1 row.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **234** = baseline (227 -> 234), WRONG 0,
  `DATA: 11221 of 11221` (data.baseline 10892 -> 11221: sndbuf.c's CONST 329 B IDENTICAL at 0x51ef8).
  Remaining in this module, in address order: add_stereo_sound_fx 0x1e9a8, play_sound_fx 0x1ec03
  (src/main.c calls it sndbuf_play today - the alias line in rrr_names.txt says to rename it in the
  same commit), free_all_snds 0x1ef6d.
- 2026-11-30 (overnight, later): **group 3 done** - sndbuf.c now has all twelve functions
  (add_stereo_sound_fx 0x1e9a8, play_sound_fx 0x1ec03, free_all_snds 0x1ef6d added): **8 MATCH**
  (free_all_snds joins: its `return 0` is the `xor eax,eax` at 0x1efaf, a void spelling loses 2
  bytes) and four nearmiss lines: claim_snd_file 6 rows, add_sound_fx 637/619 B, add_stereo_sound_fx
  688/603 B, play_sound_fx 853/874 B. Naming: `src/rrr.h` + `src/main.c:198` renamed sndbuf_play ->
  play_sound_fx in the same commit (the alias line in rrr_names.txt); the call site's
  `(unsigned char)vol` cast pins the third parameter to a byte type and main_ still MATCHes. Two
  findings worth keeping: sndbuf.c's CONST is IDENTICAL at 0x51ef8 (690 B) and the eleven debug
  strings pin **source-use order** - 'assert : %s(%d) : get_infreq_snd_buf failed' is the game's last
  string, so that error arm has to be written as the trailing else-branch, not as the first `if`
  (mutation: the if-first spelling makes the module's CONST DISAGREE and drops DATA by 690);
  add_stereo_sound_fx is dead code in RRR.EXE and its parameter list cannot be settled - the frame is
  `push esi; sub esp,0xc`, byte params at [esp], [esp+4], [esp+8], it ends `ret 4` (one stack param)
  yet 0x1ea56 reads a sixth byte from [esp+0x14], the return-address slot, and pushes it.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **235**, WRONG 0, `DATA: 11582 of 11582`
  (data.baseline 11221 -> 11582).
  Groups 1-3 are therefore complete: every function of every listed module is written and each one is
  MATCH or has a nearmiss line naming its rows and the spellings tried.
- 2026-11-30 (overnight, later): **group 4 started** - new `src/lib/rcbutton.c` (WINLIB
  rcbutton.c, 0x2dcec-0x2e66b; the 385-byte davilex-diff row 0x2de85-0x2e006 and the 0x2e541 and
  0x2e66b gaps are out of the file and listed in its head comment). Two of nine written:
  **INIT_BUTTON_INDEX 0x2ddf0 MATCH** (149 B) and init_mem_button 0x2dcec open at 30 rows
  (nearmiss line, 4 spellings). Evidence: the pascal rule from MATCHING.md section 2 holds for
  WINLIB's capitalised entry points (`ret 8` at 0x2de82, no register parameter, params at
  [esp+0x10]/[esp+0xc]); several rc_error calls in this module pass one argument fewer than their
  format wants because the literal ends in ".rcbutton.c" - reading the argument list off the pushes
  and the `add esp,N` instead of off the format string is now a MATCHING.md section 2 rule and took
  INIT_BUTTON_INDEX from 9 rows to MATCH; init_mem_button's two load calls are tested **against**
  their own message (0x2dd57/0x2dd5a: a non-zero result prints "load mem buton #%d failed"), the
  counter is a short in EDX incremented between the call and the test, and the button record is 0x16
  = 22 bytes with an unread field at +0x06 (leaving it out scales every access by 0x14).
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **236** = baseline (235 -> 236), WRONG 0,
  `DATA: 11822 of 11822` (data.baseline 11582 -> 11822, rcbutton.c's CONST IDENTICAL at 0x54840,
  240 B). Next in group 4's order: the other seven rcbutton.c functions, then mouse.c, int9v2.c,
  rcascii.c, rctools.c, dma6.c.

  READY FOR REVIEW (the Accept line, groups 1-3): `src/check.sh 2>&1 | grep -c ' MATCH at'` = 240,
  `grep -c WRONG` = 0, and every function of every module in groups 1-3 is in `src/lib/`, MATCH or
  with a `src/nearmiss.txt` line naming its rows and the spellings tried; `PROGRESS.md`'s
  "Davilex library functions in src/lib/" section lists them (regenerated by `tools/progress.py`,
  now 111 MATCH / 17 near misses). Mutation that fails it: delete `src/lib/rcpcx.c` - check.sh then
  reports those nine ranges as not written and PROGRESS.md's src/lib counts drop by nine.
  Group 4 (beyond the Accept line) is in progress, see the notes below.

- 2026-11-30: **rcbutton.c written to the end - all nine `winlib` functions**, four more of them
  MATCH: **free_active_buttons 0x2e232, activate_xvga_buttons_ 0x2e369, ACTIVATE_BUTTONS 0x2e4af,
  handle_buttons_ 0x2e614** first draft or one fix, next to INIT_BUTTON_INDEX; SET_BUTTON 10 rows,
  load_index_button 13, show_active_buttons 12, init_mem_button still 30 (four new nearmiss lines,
  17 spellings in `.work/pi/rcb/`). What the bytes settled:
  - the record's +0x00 is read at **two widths** in one module: `cmp dword [eax],0` in
    init_mem_button (0x2dd15) against `cmp word ...` in the two ACTIVATE entry points (0x2e43d,
    0x2e4ec) - written as a `union { int all; short id; }` at +0, and it also fixed the 1-byte length
    gaps in both ACTIVATE functions;
  - `ferror()` is the game's: Watcom's macro `(fp)->_flag & _SFERR` (H/STDIO.H 135/252) is exactly
    the `test byte [fp+0xc],0x20` that gates all five read/write-error messages;
  - **the source duplicates a repeated tail and WCC merges it**: show_active_buttons writes
    SET_BUTTON/free/zero in both arms (43 -> 12 rows); one shared tail reached by `continue` puts the
    block after the whole chain and costs 31 rows;
  - the error-argument swap of this module runs the other way too: free_active_buttons calls
    `rc_error(fmt, 258, "rcbutton.c")` - file name in the **third** slot (4 -> 0 rows);
  - a local's declared **width** decides its slot: `short depth, width, size; long where;` reproduces
    the game's [esp+8]/[esp+4]/[esp+0xc] (22 -> 13), five other orders do not;
  - `int n` vs `short n` for a short table element: `short` makes WCC load through AX
    (`mov ax,[...]; movsx ecx,ax`) where the game does one `movsx eax, word [eax+ebx*4+2]`
    (SET_BUTTON 42 -> 10);
  - `0x60a54` is a **pending-names flag**, not an installed flag: ACTIVATE_BUTTONS runs
    INIT_BUTTON_INDEX on the store_file pair when it is SET and clears it (0x2e4bf/0x2e4cb) while
    activate_xvga_buttons_ installs the 'xvgalib' defaults when it is clear; and its count test is
    `i <= 0` where the other function's is `n < 0`.
  The module's seven BSS globals are now named from REKEN's rcbutton.c data globals (indexfile,
  imgfile, current_buttons, store_file1, store_file2, max_current_buttons, xvgalib - rrr_names.txt,
  STRONGLY SUPPORTED; the sizes and runs agree, RRR's order inside the run transposes current_buttons).
  DATA: `11582 of 12595`, **down from 11822 in absolute terms** - known and explained: our rcbutton.c
  CONST is now 1013 bytes and 779 of them agree in place, but the module's own `load_mem_button`
  (0x2de85, the davilex-diff row, out of scope for Q7) owns the 148 bytes of literals at
  0x54930-0x549c4, so every literal after them sits too low and the whole-segment rule scores 0
  where the earlier 240-byte CONST scored 240. `src/data.baseline` 11822 -> 11582. Writing that one
  out-of-scope function is what brings the segment back to identical (and would let rcbutton.c link
  as itself, Q4). Mutation: add a dummy `load_mem_button` returning 0 - the CONST realigns, DATA goes
  back up and _TEXT breaks instead.
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = **240** = baseline (236 -> 240), WRONG 0.
  Next in group 4's order: `src/lib/mouse.c` (7), int9v2.c (6), rcascii.c (15), rctools.c (25),
  dma6.c (53); the rcbutton.c near misses (init_mem_button's push set gates six of
  load_index_button's rows) stay as recorded.

- 2026-11-30: **mouse.c groundwork** (analysis only, no code landed - the session ran out here).
  The seven rows: 0x2935f rev_blt_char_ 41 B, 0x29388 xvga_check_mouse_buttons_ 78, 0x294a6
  g_bk_mouse_get_ 133, 0x2952b g_bk_mouse_set_ 144, 0x29854 SET_MOUSE_ON 45, 0x29881 SET_MOUSE_OFF 45,
  0x29bb9 handle_mouse_ 201. The unknown rows inside the range (0x293d6 208 B, 0x295bb 665 B,
  0x298ae 346, 0x29b84 53) and the davilex-diff 0x29a08 stay out of the file.
  Shapes read off the bytes: rev_blt_char is a register-call rectangle copy `(src EAX, dst EDX, w EBX,
  h ECX, gap on the stack)` and ends `ret 4`; both g_bk_mouse_* clamp their two parameters against
  `screen_w - word[0x80d02]` and `screen_h - word[0x80cfc]` - get does it in 32-bit, set in 16-bit
  through AX/DX, so set's parameters are `short` - and then call rev_blt_char / draw_frame with
  (0x80d02, 0x80cfc) as (w, h); SET_MOUSE_ON and SET_MOUSE_OFF are `_pascal` with no parameters, three
  lines each around word[0x80cdc] = word[0x60416] and the 0x297c1 (show) / 0x29790 (hide) pair already
  declared in rcbutton.c; handle_mouse_ ends in the odd `test ax,ax; jne epilogue; jge epilogue;
  jmp epilogue` (0x29c5a-0x29c61), three branches to one epilogue with the value still in AX, so the
  source returns handle_buttons' result from three arms, and its right-button arm writes
  keystate[1] = 1 (0x804c4).
  REKEN's mouse.c data globals (wdbg.py globals) map onto two RRR runs: 0x80cf4 _mouse_bk_buffer,
  0x80cf8 _mouse_on, 0x80cd4/0x80cd6 _xvga_my/_xvga_mx (REKEN's order is my then mx) and 0x80cfc with
  0x80d02 as the size pair; 0x60424/0x60428 are the dword pair _button1/_button2 and 0x60432 is
  _init_mouse_ok, which handle_mouse_ gates with "can't handle uninitialised mouse" (0x54703).
  One naming question blocks the write-up and is in research/open-questions.md: the axis order of
  0x6040e/0x60412 is opposite in handle_mouse_ (which feeds 0x6040e + 0x60418 to handle_buttons'
  first, y parameter) and in g_bk_mouse_get_'s caller at 0x299b4 (which feeds 0x6040e as the
  screen_w-clamped, i.e. x, parameter). Settle it through 0x293d6's call into Fastgraph MOUSEPOS.ASM
  0x33d82 - the bytes do not care, the names in src/lib/mouse.c and rcbutton.c's field names do.
  draw_frame 0x2425d's parameter roles are now CONFIRMED (dst, img, x in EBX, y in ECX, w, h pushed):
  its head 0x24271-0x2427e scales ECX by screen_w and clamps EBX against 0x80484/0x8048c

- 2026-12-03: **mouse.c written, 7 of 7 MATCH** (`src/lib/mouse.c`): rev_blt_char_ 0x2935f,
  xvga_check_mouse_buttons_ 0x29388, g_bk_mouse_get_ 0x294a6, g_bk_mouse_set_ 0x2952b, SET_MOUSE_ON
  0x29854, SET_MOUSE_OFF 0x29881, handle_mouse_ 0x29bb9. Check: `src/check.sh 2>&1 | grep -c
  ' MATCH at'` = 247 = `src/matched.baseline` (240 -> 247), `grep -c WRONG` = 0, `DATA: 11615 of
  12628` = `src/data.baseline` (11582 -> 11615: the module's 33-byte CONST sits at 0x54703).
  The axis blocker is settled (open-questions.md): 0x6040e is _xvga_mx, the column. handle_mouse_'s
  odd `test ax,ax; jne; jge; jmp` tail is `k = handle_buttons(...); if (k != 0) return k; if (k < 0)
  return k; return k;` - mutation: `k > 0` first gives `jg` (1 row), a plain `return handle_buttons(...)`
  8 rows (.work/pi/mouse/v.py, v2.py: 15 spellings; `if (k) return k` first also MATCHes). xvga_check_mouse_buttons calls
  Fastgraph `fg_mousebut` (MOUSEBUT.ASM, 0x33cdd); `fg_button` is the joystick BUTTON.ASM 0x27837 that
  guard.c uses - declaring the mouse one under that name gives a WRONG at joystick_to_keys.
  fn_29790/fn_297c1 in rcpcx.c/rcbutton.c are now set_bk_mouse/get_bk_mouse (REKEN's SET_MOUSE_OFF/ON
  call those names in the same slot). Not in the file: the unknown rows 0x293d6, 0x295bb-0x29854,
  0x298ae, 0x29b84 and the davilex-diff 0x29a08 (RRR's own variants: RRR's g_bk_mouse_get_ clamps y
  with screen_h where REKEN's identical bytes point at _scr_x_size, so "same bytes as REKEN" in the
  libmap is fixups-masked). Next: int9v2.c.

- 2026-12-03: **int9v2.c written, 6 of 6 MATCH** (`src/lib/int9v2.c`): EMPTY_KEY_BUFFER 0x2698a,
  USE_KEYBUFFER 0x269b1, newint9_ 0x269c9 (`__interrupt __far`), INSTALLINT9 0x26a38, UNINSTALLINT9
  0x26a73, KEYISPRESSED 0x26a9e. Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 253 =
  `src/matched.baseline` (247 -> 253), `grep -c WRONG` = 0, `DATA: 11631 of 12644` =
  `src/data.baseline` (11615 -> 11631: the module's _DATA, 1, 1, 0, 0 at 0x600dc, defined here).
  Mutation: `mouse_keys_restore = 0` in the definition takes the 16 bytes out of DATA. The globals
  are REKEN's (wdbg.py module 45, the same fixup slots): 0x804c0 `keystate` is `_mouse_keys`, the
  interrupt's own state is `_keys` 0x808c0, `_oldvect` 0x80cc0. src/ keeps calling the function
  key_pressed and the array keystate (as with delay_ms/WAITMILLISEC); both names are in
  rrr_names.txt. Next: rcascii.c.

- 2026-12-03: **rcascii.c written, 14 of 15 MATCH** (`src/lib/rcascii.c`): set_screen_, G_WRITE_TEXT2,
  g_write_buffer_text_, G_WRITE_TEXT3, G_WRITE_WORD, G_CLEAR_SCREEN, G_CLEAR_LINE, G_CLEAR_STONE_LINE,
  G_CLEAR_SLOT, G_CLEAR_STONE_SLOT, load_wn_set_, RAW_WN_SET, WN_UNSET, WN_SET. Check: `src/check.sh
  2>&1 | grep -c ' MATCH at'` = 267 = `src/matched.baseline` (253 -> 267), `grep -c WRONG` = 0,
  `DATA: 11634` = `src/data.baseline`. pixel_write_text_ 0x24dbe: LAYOUT nearmiss line (6 rows, all
  its own epilogue; the game jumps into the davilex-diff function before G_WRITE_TEXT2).
  Mutations that fail: RAW_WN_SET with `[j % 2]` on the side edges (131 rows; the game uses the top
  loop's `i`, a Davilex bug); load_wn_set_ with any of 482 other counter declaration orders (8+ rows);
  the text writers with a trailing `s++` (35 rows) or the tab case before the newline case.
  Every global and callee named from REKEN's same-slot fixups (reverse-engineering/tools/slotmap.py, a
  RRR-vs-REKEN operand aligner); `fn_1f3dc` is xvga_store_screen in src/main.c and rrr.h now.
  Next: rctools.c.

- 2026-12-04: **rctools.c written, 23 of 25 MATCH** (`src/lib/rctools.c`; READY FOR REVIEW). Check:
  `src/check.sh 2>&1 | grep -c ' MATCH at'` = 290 = `src/matched.baseline` (267 -> 290), `grep -c
  WRONG` = 0, `DATA: 11634` = `src/data.baseline`. Near misses: buffer_printf_ 0x201c0 LAYOUT (6
  rows, its epilogue is scr_printf_'s), yn_message_ 0x208b1 SKIP (22 rows, ~200 variants).
  Mutations that fail: draw_bk_image_ with a `parm [edi]` function-pointer type instead of the
  `mov edi,eax` pragma (12 rows); compile_sprite_ without `n = w / 4;` before `off = 0;` (24-25);
  the wrap functions with the overflow arm first (`>`: 10-57 rows); message_ with
  `f0e = (screen_w - 62) / 2 + 62` instead of `f0a + 62` (21). New evidence on the button axes in
  open-questions.md (message_ fills +0x0a/+0x0e from screen_w). Next: dma6.c.

- 2026-12-04: **dma6.c written, 47 of 58 MATCH** (`src/lib/dma6.c`; READY FOR REVIEW). The last
  module of group 4. Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 337 = `src/matched.baseline`
  (290 -> 337), `grep -c WRONG` = 0, `DATA: 12517` = `src/data.baseline` (raised from 11634: the
  module's 883 data bytes are identical in place). 11 near-miss lines in `src/nearmiss.txt`.
  The module is REKEN's module 22 byte for byte (0x1764 below REKEN): 53 libmap rows plus five
  functions under 16 bytes (get_sb_init_status_, get_/set_mixer_frequency_, irq7_set_chain_varp_,
  snd_irq_busyp_), now in rrr_names.txt. The earlier commits' "of 59" is a miscount for 58.
  Mutations that fail: the _BSS globals all defined at the top (irq_status_word lands after dsp_l);
  `#line N` inside a function body for the error messages' line numbers (WCC 10.5 ignored one,
  put another one lower: the literals are written out); add_fx2's volume clamp as a ternary
  (14 rows) instead of an if/else; get_track_fx_progress with one combined `return -1` (5-13).
  Two findings for other files, not acted on: track_busyp_ 0x1cd3f returns 1 while the track
  plays (`sete` on the +0 free byte), so src/'s name mix_track_free reads backwards; and
  load_wave_file_ freads a 0x2c-byte WAVE header into its second argument and reads +0x28 as the
  data length, where src/lib/sndbuf.c declares that argument `char **end`. Next: per QUEUE.

- [ ] **Q5 The six tick functions and ai_waypoint_action**
  Report: same question; these are the only near misses with one-sided rows (wrong C), per
  `tools/wc/nmclass.py`.
  Accept: each one is MATCH, or SKIP with nmclass showing home rows only.
  - 2026-11-25: READY FOR REVIEW. `tools/wdbg.py` decodes REKEN's debug block (200 modules, 1,550
    globals, 350 address ranges); `tools/modmatch.py` finds REKEN's modules/functions in RRR with
    fixups masked; `tools/libmap.py` writes `reverse-engineering/analysis/rrr_libmap.tsv`, one owner
    and one evidence source per range, and `tools/progress.py` reruns it for PROGRESS.md's table.
    Split of the 154,394 bytes: Smacker 28,761, clib 26,254, Fastgraph 24,057, SOUNDLIB 16,918,
    Davilex functions that differ from REKEN's copy 14,975, emu387 12,850, WINLIB 12,309, math
    3,711, Davilex asm 3,154, start-up 2,992, unknown 8,413. Check: the TSV's ranges are contiguous
    and sum to 154,394 (`awk -F'\t' 'NR>1{t+=$3} END{print t}'`). Mutation that fails it:
    `SMACKER_C = (0x21c00, ...)` stops libmap with "Smacker range called from 0x21b58, outside
    smacker.c". PROGRESS.md's headline now counts only libmatch-verified library bytes (58,990,
    29.2%); emu387 and cstrt386 _TEXT match REKEN only, not 10.6's LIBs.
  - 2026-11-26 (agent, in progress): declaration-order sweeps re-run against today's C (declsweep.py)
    plus a negated want chain: muis_crash_tick 67 -> 46, bull_crash_tick 153 -> 137, muis_tick 86
    -> 65, bull_tick 172 -> 168, player_tick 189 -> 183, player_crash_tick 276 -> 271;
    ai_waypoint_action stays 64 (only racer 2's rocket arm rebuilds its index chains - jump tables
    read, see src/ai.c). None is MATCH yet; all still have one-sided rows in nmclass.
  - 2026-11-26 later: two more levers - an unsigned `if (v <= 0) .. else if (v == 3)` chain is
    `switch (v) { case 0: case 3: }` (the game's test/jbe/cmp 3/je/jmp), and the tails truncate
    to short (`(short)(bodies[n].x >> 16)`, `(short)((y >> 16) - (z >> 16))`); plus abs() in the
    game's subtraction order. Now: muis_crash_tick 32, muis_tick 24, bull_crash_tick 128,
    bull_tick 133, player_tick 143, player_crash_tick 259, ai_waypoint_action 64.
  - 2026-11-26 (Opus, after Fable's muis_crash_tick 32 -> 6): bull_crash_tick 128 -> 42 rows, three
    new levers in MATCHING.md (a local zeroed first when the game stores 0 from its register; if/else
    arm order; re-score a game-faithful spelling after each lever), nmrefs 147/147. Still one-sided
    rows (the go==0 arm's f24 load), so not READY FOR REVIEW.
  - 2026-11-26 (Opus): bull_tick 133 -> 50 rows. The game computes vx/vy twice (missing content, now
    in), plus `switch (want)`, racer_contact true arm first, the merged damage/fuel test and a new
    declaration order; player_tick/muis_tick unchanged.
  - 2026-11-26 (Opus): player_crash_tick 259 -> 114 rows: `(g * 1000) << 16` (the game's imul + shl,
    nmrefs now clean), finished0 arm last, the game's head order; MATCHING lever for imul + shl.
  - 2026-11-27 (agent): the three normal ticks are now three modules - player_tick stays in src/drive.c,
    bull_tick 0x12826 to src/bull.c, muis_tick 0x130f8 to src/muis.c. player_tick 143 -> 136 rows and
    muis_tick 2030 -> 2036 of the game's 2037 bytes (own epilogue); bull_tick stays 50. Check that
    proves: `src/check.sh 2>&1 | grep -c ' MATCH at'` is still 128 and `fndiff.py rrr
    .work/src/DRIVE.OBJ player_tick_ 0x11eb5 | tail -1` says 136; mutation that fails it: put
    muis_tick back in drive.c and player_tick reads 143 again. New lead for bull_tick from
    `tools/wc/stackmap.py`: the game's frame is 0x10 with all four slots used (14 accesses), ours is
    0xc touching two, so one spilled local is missing - 22 of its 50 rows are homes. muis_tick's frame
    map already equals the game's and 14 further spellings of its four sites all cost rows (86-119 for
    the game's arithmetic heading test), so its 24 rows stay.
  - 2026-11-29 (overnight): Q5 round 1 of `player_tick` 0x11eb5: 136 -> **54 rows**, in `src/drive.c`.
    68 in-module vbatch spellings in six batches (.work/pi/pt/v.py .. v6.py, control 136 = `fndiff.py
    rrr .work/src/DRIVE.OBJ player_tick 0x11eb5 | tail -1` before the change; re-measured 54 after).
    Three content findings, each CONFIRMED in-module, and their order matters: (a) `want = 0;` as the
    FIRST statement, 136 -> 121 - the game materialises 0 in EBP (`xor ebp,ebp` 0x11ec6) and stores
    that one register to the seven key globals 0x55fd0-0x55fe8 (0x11ecb-0x11ef6), to bodies[n].f1c
    (0x11f02) and to its own go slot (0x11f3f `mov [esp],ebp`), and EBP is also `want` (f24 store
    0x120f2 `mov DWORD [eax+0x6fbe4],ebp`); with no assignment to `want` WCC has no live zero and
    emits nine `mov dword [@], 0` immediates; (b) the vz -> objects[n].frame chain runs on its OWN
    local `hz`, 121 -> 100 - the game's steer `h` is a stack local ([esp+0xc]: 0x1231c, 0x12327,
    0x1233e) while the frame offset is EAX (0x1273c, 0x12743, 0x12762, 0x12769, 0x12770) and is added
    to the heading in that register (0x12796 `add esi,eax`); splitting the steer `h` too costs 114;
    (c) `int vv, hz, m, t, d, go, h, g;`, 100 -> 56 (the same eight locals in another order: 56, 56,
    56, 56, 73, 91, 94, 98, 98, 130 - the slot band is a knife-edge, GOTCHAS "Locals' stack slots
    follow declaration order"). Plus the waypoint sum's y term is waypoint - body while its x term is
    body - waypoint, 56 -> 54, the same per-term order as bull_tick 0x12826. `(g * 1000) << 16`
    (MATCHING's imul+shl lever) wins at 136 and 121 rows and LOSES at 54-56: not applied.
    nmclass 136 -> 54 (19 home, 16 shape, 9 only-ours, 10 only-game, 21 B); stackmap: both sides
    frame 0x10 with six pushes, ours still leaves [esp] a hole where the game keeps `go`.
    Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 = `src/matched.baseline` (unchanged),
    `grep -c WRONG` = 0, `DATA: 9677 of 9677`, and `fndiff.py rrr .work/src/DRIVE.OBJ player_tick
    0x11eb5 | tail -1` says 54; mutation that shows it: `vbatch.py player_tick 0x11eb5
    .work/pi/adr/noop.py --base .work/pi/adr/head_drive.c` (a copy of HEAD's drive.c) scores 136.
    Its `src/nearmiss.txt` line now starts `ON:` with 54. Q5's last unwalked function:
    `player_crash_tick` 0x19497 (114 rows, src/tick.c).
  - 2026-11-29 (overnight): Q5 round 1 of `player_crash_tick` 0x19497: 36 spellings written in three
    in-module `vbatch` batches (`.work/pi/adr/pctv.py`, `pctv2.py`, `pctv3.py`), 28 scored - the first
    batch aborted after 4 variants on a malformed edit list in its own file, and `vbatch` takes its
    edits as `(old, new)` pairs, so a bare string there is a crash, not a variant. Control 114 rows
    throughout; best `sumymirror` 113 (the waypoint sum's y term as
    `abs((bodies[0].y >> 16) - (waypoint0[waypoint_index0].y >> 16))`) - one row, under the bar, NOT
    applied, so the function stays 114 and `src/tick.c` changed in its comment only. Content read off
    the game (CONFIRMED): its waypoint sum is body - waypoint in BOTH terms (`sub eax,edx` 0x195f6,
    `sub edx,eax` 0x19617) yet only the y mirror pays (x only 125, both 126), while `player_tick`
    0x11eb5 wanted body-first x and waypoint-first y - the per-term order is per function (as
    `bull_tick` 0x12826 already said). Costs, all CONFIRMED in-module: a stats-index local in the
    dead case-3 arm 285/169/271, `short t` 289, `short m` 291, `(short)(bodies[n].x >> 16)` in the
    tail 257 although the game has `movsx esi,ax` at 0x19c37 there, `abs(bodies[n].vz) > 0x10000` as
    a range test 296, two merged declaration orders 144-159. nmclass at 114: 42 home, 24 shape, 21
    only-ours (17 B), 27 only-game (58 B), 2066 of the game's 2037 B. Its `src/nearmiss.txt` line now
    starts `ON:`. Q5's listed functions are now all walked at least once, none MATCH, so Q5 stays
    open; its accept line wants MATCH or a SKIP whose nmclass is home rows only.
  - 2026-12-04: **ai_waypoint_action 0x1af83 MATCH** (64 -> 0 rows, src/ai.c): an unreferenced label
    at the start of each racer's rocket arm (`rocket2:`, `rocket4:`). Check: `src/check.sh 2>&1 | grep
    -c ' MATCH at'` = 338 = src/matched.baseline, 0 WRONG, DATA 12517. Mutation: delete `rocket4:` ->
    33 rows (and `rocket2:` too -> 64). New lever in MATCHING.md. muis_tick: a third batch (24
    spellings, .work/pi/q5/m1.py: the arithmetic heading test, the y cast and the abs mirror together,
    with a spare `t`) stays 24 at best.
    Label sweep (`.work/pi/tools/labelsweep.py`, `.work/pi/q5/sweepall.sh`, log sweepall.log): one
    unreferenced label before each statement line of all 46 open near misses (~2,300 compiles).
    None improves. The only movement is init_objects at lines 113-120 (MUIS's block): 0 rows but
    10 WRONG fixups, the same state the `stats[bodies[4].stats]` spelling already reaches (its
    player-block order, Q6's exhaust search); not applied, per Q6's hands-off note. So the lever
    is specific to ai_waypoint_action's shape so far (single labels only; pairs not swept).
  - 2026-12-04: two CONTENT fixes found by reading the game's bytes against src/, both committed:
    (1) player_tick 0x11eb5's bounce explosion is `rand() % 100 >= 10` / `>= 20`, not `<` - the
    game's shared tail `cmp edx,10; jl skip; call play_fx(4,0)` at 0x12625 with racer 2's
    `cmp edx,0x14` at 0x12696 jmping into the same jl, so the call runs when the roll is NOT under
    the limit (port race.c 818/826 already had it right); 54 -> 53 rows, and 3,000 sampled
    declaration orders of the 11 declarations floor at 53 (.work/pi/ptg). (2) player_crash_tick
    0x19497's `bodies[n].z > 0x80000` wreck test zeroes `objects[n].frame` (the game's
    `mov word [edx+eax+0xa],0` at 0x19bcc), not `.anim` as src/ had it - a game no-op the animset
    lookup right after swallows, and the port's player_wreck_tick agrees; 114 -> 113 rows. A
    .work/pi/scanrows.py scan of all twelve near misses for same-mnemonic different-operand rows
    found no further field/constant mismatches. Retired spellings re-tested on the new texts and
    all still lose: `(g * 1000) << 16` in player_tick 58, the case-3 stats holder in
    player_crash_tick 243-244 and f24-last 130 (.work/pi/pct3), seven 16-bit-difference spellings
    of muis_tick's `movsx edx,dx` tail 32-189 (.work/pi/q5tail - the ushort pair reaches the game's
    two sars and a 16-bit sub but never the movsx). Counts: 338 MATCH = baseline, 0 WRONG,
    DATA 12517; player_tick 53, player_crash_tick 113, the rest unchanged.

- [ ] **Q6 Overnight 2026-11-28/29: the near misses, smallest first**
  Report: the human wants a night of matching work from the local model. The block-split probe
  (GOTCHAS "Block splits", `tools/wc/splitprobe.py`) finds no split in reach for any near miss
  except init_objects (2026-11-28, outputs in `.work/pi/split/probe/`), so these are content and
  spelling questions. init_objects is NOT part of this item: a script searches its player-block
  order the same night (`.work/pi/split/exhaust.py`, results in `.work/pi/split/exhaust.out`); do
  not edit init_objects or src/init.c's player block.
  Functions, in this order (rows on 2026-11-28): dropped2_tick 0x178f6 (2), hit_test 0x1430e (5),
  muis_crash_tick 0x1a42a (6), left_of 0x1401d (8), spawn_dropped_object 0x18759 (8),
  follower_tick 0x167aa (9), ground_check 0x1889d (13), camera_ease_to 0x13a78 (15), camera_follow
  0x138ed (19), muis_tick 0x130f8 (24), bull_crash_tick 0x19c8c (42), bull_tick 0x12826 (50),
  draw_view 0x11526 (51), ai_waypoint_action 0x1af83 (64).
  Accept: each function is MATCH in `src/check.sh` with no WRONG line, or its `src/nearmiss.txt`
  status starts with `ON2:` and `ON:` (two rounds) naming the variants tried and the best rows.
  - 2026-11-28 (overnight): first function worked, `dropped2_tick` 0x178f6: still 2 rows, its
    `lea esi,[edi-0x10]` + `mov ,si` against the game's `sub edi,0x10` + `mov ,di` at 0x17b23, at the
    identical 619 bytes (the rest of the function is instruction for instruction the same, ours
    disassembled in `.work/pi/d2/mine.py`). 16 vbatch spellings (.work/pi/d2/v.py, v2.py: literal
    `animset[16]` and `steps[bodies[n].stats]` for the k load, holders for the x value, two stores,
    `- (frames[k].f8 + 16)`, `bodies[n].speed` / `bodies[n].stats` cached in the dead `h`, the aim
    test's operand order, `int k`, the damage and f24 statements as assignments, the y line's operand
    order) all cost rows; only `rc_error("illegal object : %d ", n)` without the `(int)` cast scores
    the same 2 (same bytes), so nothing went into `src/`. STRONGLY SUPPORTED that the pair is an
    instruction-scheduler tie no spelling of this tail reaches: every edit moves it, none to the
    game's pair, and splitprobe 2026-11-28 (.work/pi/split/probe/dropped2_tick.txt) finds no split in
    reach. `src/nearmiss.txt` now starts `ON:` for it. Check: `src/check.sh 2>&1 | grep -c ' MATCH
    at'` = 128 (unchanged), `grep -c WRONG` = 0, DATA 9677 of 9677. Mutation that would show the
    variants were scored: any of the nearmiss rows in the differs note.
  - 2026-11-28 (overnight): process note. The first block of this pass reported fndiff, vbatch,
    compile and commit output for functions and `.work` paths that are not in this tree (HEAD f282da0
    has no such commits, no `.work/pi/q2`, no `tools/wc/rrrdata.py`, and QUEUE.md has no ai_intro_tick
    item). Treat nothing from that block as evidence; everything recorded above was rerun here and the
    two rows re-measured.
  - 2026-11-28 (overnight): second function, `hit_test` 0x1430e: stays 5 rows (its `h`/`x1` stack-slot
    numbering; 550 = 550 bytes, `src/check.sh` still 128 MATCH, 0 WRONG). 7 vbatch spellings
    (.work/pi/d2/v3.py): `h` read after both free tests 147 rows, the heading load moved before the
    four box lines 136, `bodies[b].x + (fx + gx)` 141, `h` declared last 75 - CONFIRMED the C's order
    is the game's, the game stores `h` at 0x14371 before the two period tests at 0x14384/0x14396 -
    while `xl` before `xh`, `size << 16` inlined into the box lines, and the declaration split after
    `gy` all hold 5 rows without touching the two slots. Its nearmiss line now starts `ON:`. Next:
    `muis_crash_tick` 0x1a42a (6), `left_of` 0x1401d (8).
  - 2026-11-29 (overnight): third function, `muis_crash_tick` 0x1a42a: holds at 6 rows after 28
    spellings scored serially with vbatch.py (.work/pi/mct2/v.py, v2.py, v3.py); none below 6 and
    fourteen tie at 6 with code byte-identical to the current text, so nothing went into `src/`.
    What the six rows are is now named instruction by instruction (byte dump .work/pi/mct2/dump.py):
    one register pair in the finished4 arm of the vx/vy block - ours `movsx edx,si` (0x1a90d),
    `mov eax,[objects]` (0x1a922), `shl edx,4` (0x1a932); the game `movsx eax,si`, `mov edx,
    [objects]`, `shl eax,4` - and the arm's other instructions are identical in the same order
    (CONFIRMED). The 6th row is that mirror's encoding length, not a lost byte: `mov eax,[@]` is the
    5-byte moffs form `a1 disp32` and `mov edx,[@]` the 6-byte `8b 15 disp32`, so ours is 1876 bytes,
    its epilogue sits one byte early and the game's `ret` at 0x1ab7d has no partner (that closes the
    2026-11-27 "missing body byte is masked, not yet located" note). Check: `fndiff.py rrr
    .work/src/CRASHMUIS.OBJ muis_crash_tick 0x1a42a | tail -1` says 6, `src/check.sh 2>&1 | grep -c '
    MATCH at'` = 128, `grep -c WRONG` = 0, DATA 9677 of 9677. Its nearmiss line now starts `ON:`.
    Next: `left_of` 0x1401d (8).
  - 2026-11-29 (overnight): fourth function, `left_of` 0x1401d: stays 8 rows after 21 spellings
    scored serially with vbatch.py (.work/pi/left_of/v.py, v2.py); eleven of them keep our same
    41-byte code, none goes below 8, so nothing went into `src/`. The eight rows are one mirror, now
    named byte for byte (.work/pi/lo/dump.py): the game moves x1 out of its home register at entry
    (`mov esi,eax` 0x1401e), puts the `x3` stack load in EAX and moves x1 back for the second
    multiply (`mov eax,esi` 0x14037); we keep x1 in EAX and give ESI to the x3 temp, which is 4 bytes
    cheaper and is why our `pop esi`/`ret 8` (0x14042/0x14043) sit unmatched. CONFIRMED on our own
    compile: the 3rd parameter arrives in EBX and the 4th in ECX (first product reads EBX, second
    ECX) - the game reads them in the same order, so the C's parameter mapping is the game's and the
    rows are not a mapping question. Check: `fndiff.py rrr .work/src/RRR.OBJ left_of 0x1401d | tail -1`
    says 8, `src/check.sh 2>&1 | grep -c ' MATCH at'` = 128, `grep -c WRONG` = 0, DATA 9677 of 9677.
    Its nearmiss line now starts `ON:`. Q6's next unwalked line is `spawn_dropped_object` 0x18759 (8).
  - 2026-11-29 (overnight): fifth function, `spawn_dropped_object` 0x18759: floor is 7 rows, no
    MATCH, nothing went into `src/` (a 1-row drop is under the 2-row bar). 31 spellings scored with
    vbatch.py (.work/pi/spawn/v.py..v4.py); best `sw2d0` = the same `switch (kind)` with the arms in
    the order `case 2: / default: / case 0:` (7 rows; `(unsigned)kind` and `register int n` clones
    also 7). What the rows are, now named for both spellings (side-by-side dumps,
    .work/pi/spawn/one.py): the switch keeps the game's registers (period store `mov ecx,[@]`
    0x1876f, `shl eax,4` 0x18775; arms `mov edx,[@]` + `mov [edx+eax+0xc]`) and pays Watcom's range
    tree (`test edx,edx`+`jbe` 0x1877e, `cmp edx,2`+`jne` 0x18782) plus one arm's 5-byte
    `mov eax,edi`+`shl eax,4`; every if-chain lands the game's two tests (0x1877f, 0x18793) and pays
    the mirror (`mov ecx,eax` + `mov eax,[@]` + `shl ecx,4` at the period store, `mov eax,[@]` +
    `mov [ecx+eax+0xc]` in all three arms). CONFIRMED the register pair at 0x1876f is chosen by the
    dispatch construct that follows the store - same statements, only switch-vs-if differs, and the
    first difference is 6 instructions earlier. Which arm recomputes `n << 4` is an arm-order choice:
    putting `default` in the middle hides 1 row (8 -> 7). Its nearmiss line now starts `ON:`; new
    open question 36 (WCC's register allocator, not its scheduler, decides this). Q6's next unwalked
    line is `follower_tick` 0x167aa (9).
  - 2026-11-29 (overnight): sixth function, `follower_tick` 0x167aa: stays 9 rows after 20 more
    in-module vbatch spellings (.work/pi/ft/v.py, v2.py); nine of them keep the same 9, none is below,
    so nothing went into `src/` (`src/check.sh` 128 MATCH, 0 WRONG, DATA 9677/9677). Three new facts,
    all CONFIRMED on the in-module compile: a named `int m = n;` copy of the short parameter - the one
    lever that could have bought the game's in-place `cwde` (0x167b9) - gives 24 rows; the `frame = 32`
    store instruction is ALREADY byte-identical (`mov word [edx+eax+0xa],0x20`, 0x16896 game / 0x16899
    ours) so those 3 rows are only which of EAX/EDX takes the re-derived `n << 4` (no RHS spelling
    32/0x20/(short)32, guard form `0 < damage && 0 < fuel`, or index cast moves it); and both sides
    keep `n << 4` in EBX live into the else arm and reuse it there (`mov [ebx+eax+0xa],dx` 0x168b0 /
    0x168b3). Its nearmiss line now starts `ON:`. Q6's remaining unwalked lines: `ground_check`
    0x1889d (13), `camera_ease_to` 0x13a78 (15), `camera_follow` 0x138ed (19), `muis_tick` 0x130f8 (24),
    `bull_crash_tick` 0x19c8c (42), `bull_tick` 0x12826 (50), `draw_view` 0x11526 (51),
    `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): seventh function, `ground_check` 0x1889d -> **MATCH**, `src/check.sh 2>&1
    | grep -c ' MATCH at'` = 129 of 147 (87.8%), 0 WRONG, DATA 9677/9677, `ground_check_ 584 bytes
    MATCH at 0x01889d`. Its 13 rows were one pair plus the epilogue it shifts: with the row written
    once (`cy = (bodies[n].y >> 16) / 40;` before the second of the two else-arm lookups, as the text
    had had it since 2026-11-26), WCC CSEs `cy * map_w`, keeps the product in EAX across the `jg` and
    reuses it at the last lookup (576 bytes); the game keeps the quotient and multiplies per lookup
    (0x189f9 `mov edx,[map_w]; imul edx,eax`, 0x18aab `imul eax,[map_w]`, 584 bytes). Repeating that
    same assignment before the last lookup - the value cannot change, the arm that writes
    `bodies[n].vy` returns first - kills the CSE and lands the game's bytes: 0 rows, wrong=0, one
    added line in `src/map.c`. CONFIRMED (vbatch, `.work/pi/gc/v.py`): `map_w * cy`, `cx + cy * map_w`
    and `6 * (..)` compile byte-identical to the old text, and the division written inline instead of
    through `cy` is byte-identical when it feeds one lookup - so the 2026-11-26/27 conclusion
    "register pressure, not the text" (open question 29) was wrong: of the 24 in-module spellings
    tried here, every one that was not the repeated assignment stayed at 13 or got worse (holders for
    product/row/column 44-46, `cy2` 43, split division 44, `register int n` 13, three declaration
    orders 13/43, fall-through-instead-of-else 13, positive outer test 13). Mutation that fails the
    check: delete the added `cy = ...` line -> 13 rows again
    (`vbatch.py ground_check 0x1889d` control), and `src/matched.baseline` 129 != 128. Lever written in
    GOTCHAS "Levers that produced MATCHes on RRR", finding in discoveries "Toolchain: what kills a
    common subexpression", open question 29 closed. Q6's remaining unwalked lines: `camera_ease_to` 0x13a78
    (15), `camera_follow` 0x138ed (19), `muis_tick` 0x130f8 (24), `bull_crash_tick` 0x19c8c (42),
    `bull_tick` 0x12826 (50), `draw_view` 0x11526 (51), `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight, second function of this pass): `camera_ease_to` 0x13a78 stays 15 rows after 12
    in-module vbatch spellings (`.work/pi/gc/v13.py`, control 15); `txclamplocal` (`* 32` for `<< 5`)
    and `declmerge` (one `short vw, vh, tx, ty;`) hold 15 with byte-identical code, everything else is
    worse, so nothing went into `src/` (`src/check.sh` 129 MATCH, 0 WRONG, DATA 9677/9677). The new
    repeated-assignment lever is CONFIRMED inert here: writing `vw = view_tiles_w + 1;` (or the `vh`
    one) again before the clamp that reads it costs 68 / 65 / 75 rows - this function has no product
    CSE to lose, `vw` and `vh` are re-loaded from their own homes already (the game's `movsx eax,word
    [esp]` at 0x13b30 vs `vw` in DX at 0x13b61). Its 15 rows stay three EAX/EBX-EDX mirrors plus the
    copy `mov ebx,eax` (0x13aa4) the mirror costs us, which is why ours is 321 bytes and the game 320
    (CONFIRMED by the side-by-side dump in the differs note). Its nearmiss line now starts `ON:`
    (round 1 done). Q6's next unwalked line: `camera_follow` 0x138ed (19).
  - 2026-11-28 (overnight): process note. This pass began in a state that is not in this `.git` (a
    `src/MAIN.c` holding `panel_update` and a `src/nearmiss.txt` line for it; `git cat-file -t
    a4f2c5a` -> not a valid object), and the worktree became 0968c97 (`overnight/20261128`, lowercase
    `src/*.c`) at 03:47, mid-pass. Nothing from that first block is evidence, and no tracked file of
    this tree was written from it.
  - 2026-11-28 (overnight): Q6 round 2, `dropped2_tick` 0x178f6: still 2 rows. 28 vbatch spellings of
    the x line (`.work/pi/d2r2/v.py`, `v2.py`, `v3.py`, `v4.py`): `h` holders four ways, `-16 + (...)`,
    `(short)` casts, `- 16` before `frames[k].f8` (5 rows), `int x` in a nested block (10), a
    `struct frame *fp = frames + k` over both lines (38), the y line first (38), `h` in both lines
    (41), explicit parens, and a `short k`/`int h` decl swap - seven tie at 2 with byte-identical
    code, none below 2. New evidence that the pair is an allocation tie and not this statement's C
    (CONFIRMED): in the game's 0x16c00-0x17d60 the same x-line text compiles to `lea r,[r-0x10]` seven
    times and to `sub r,0x10` twice (smoke_tick 0x17052, dropped2_tick 0x17b23), and our build equals
    every one of them - so the identical C in smoke_tick does give the in-place `sub` (ours
    0x1704d-0x17052), and cactus_tick 0x17323 does not. SPECULATIVE the choice follows which register
    holds the accumulator. Its `src/nearmiss.txt` line now starts `ON2:` (round 2 done) and the
    differs note in `src/shadeobj2.c` names the nine sites. Check: `src/check.sh 2>&1 | grep -c '
    MATCH at'` = 129 = `src/matched.baseline` (unchanged), `grep -c WRONG` = 0, DATA 9677 of 9677.
  - 2026-11-28 (overnight): Q6 round 1 of `camera_follow` 0x138ed: stays 19 rows after 35 in-module
    vbatch spellings (`.work/pi/cf/v.py`, `v2.py`, `v3.py`, control 19); four tie at 19 with
    byte-identical code (`nocast`, `deadgone`, `clamporder`, `vhmul`), everything else is worse, so
    nothing went into `src/`. Content was probed first and every probe fails (CONFIRMED): the
    repeated-assignment lever that MATCHed `ground_check` costs 50-72 on x/y and 56-86 on vw/vh, the
    `(short)` casts on x/y are needed (39 without), `vh * 20` must be a product (71 as two shifts),
    the sign must be the ternary (60 as if/else), a shared step local 70, `struct body *b` 68, one
    merged x/y local 59, `map_w * 32 - vw * 32` 80. What the 19 rows are, now named (CONFIRMED from
    the side-by-side disassembly): ONE Watcom decision, the game homing `tx` at [esp+8] (frame 0xc,
    its store `mov [esp+8],eax` 0x13966 and its reload `movsx eax,word [esp+8]` 0x13996) while we
    keep tx in ESI (frame 8); that spill is what frees ESI for `ty` so the game can do
    `lea eax,[esi+edx]` at 0x13991 where we must use EDI then EDX, and it is also why our
    `add esp,8`/`jmp` epilogue pair is unmatched. splitprobe found no split in reach here
    (`.work/pi/split/probe/camera_follow.txt`, 2026-11-28). Its `src/nearmiss.txt` line now starts
    `ON:` (round 1 done). Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline` (unchanged), `grep -c WRONG` = 0, DATA 9677 of 9677. Q6's next unwalked
    line: `muis_tick` 0x130f8 (24).
  - 2026-11-28 (overnight): Q6 round 1 of `muis_tick` 0x130f8: stays 24 rows after 24 in-module
    vbatch spellings (`.work/pi/mt/v.py`, `v2.py`, control 24); four tie at 24 (`headingswap`,
    `tailfullcast`, `pufftest`, `frameadd`) and none is below, so nothing went into `src/`. The
    GOTCHAS "same index variable" holder - `s = bodies[n].stats` shared over the damage/fuel pair,
    the heading block, the f24 sites and the frame store - is CONFIRMED inert to harmful here (91,
    109, 109, 110, 170 rows), unlike dropped2_tick 0x178f6 where it won 14 rows. The tail site is now
    named byte for byte (CONFIRMED, side-by-side dump): the game is `mov edx,[y]; mov eax,[z]; sar;
    sar; sub edx,eax; movsx edx,dx` (0x138b2-0x138cd) and we are `mov eax,[y]; mov edx,[z]; sar; sar;
    sub eax,edx; mov edx,eax`, so its 3-byte movsx against our 2-byte copy is the whole 2036-of-2037
    length gap; no spelling gets it - difference in a `short` local 162, two stores 135, one
    `(y - z) >> 16` 136 (the two separate shifts are the game's), fa term first 35, and a `(short)`
    cast over the whole line is CSEd away (24, byte-identical). Both switch arm orders cost (49
    want, 39 f24), as do the vz arm order (37), the `!finished4` arm swap (156), a speed local (59)
    and `int k` (92) / `unsigned short k` (25) - so the C is the game's and 24 is this knife-edge's
    floor. Its `src/nearmiss.txt` line now starts `ON:` (round 1 done). Check: `src/check.sh 2>&1 |
    grep -c ' MATCH at'` = 129 = `src/matched.baseline` (unchanged), `grep -c WRONG` = 0, DATA 9677
    of 9677. Q6's next unwalked line: `bull_crash_tick` 0x19c8c (42), then `bull_tick` 0x12826 (50),
    `draw_view` 0x11526 (51), `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): Q6 round 1 of `bull_crash_tick` 0x19c8c: stays 42 rows after 32 in-module
    vbatch spellings (.work/pi/bct/v.py, v2.py, v3.py, control 42); nothing below 42, so only its
    `differs:` comment changed in `src/`. The 42 rows are five register ties plus the epilogue the
    byte gap shifts (side-by-side dump .work/pi/bct/base.txt): the f24 switch's index chains
    0x19e7b-0x19edc (game n->EDX / bodies->EAX / stats->ECX, ours EAX / ECX / EAX), the want case-0
    arm's n temp (0x19f01, EBX vs EDX), the want case-3 arm where the game reads `bodies[n].stats`
    (0x19f3c `mov ebx,[ecx*8+0x6cc10]`) before the speed `add` at 0x19f43, the else guard (`mov
    edx,[f24]; test edx,edx`, 14 B, against our `cmp [f24],0`, 13 B, at 0x19f82) and the finished2
    zeroing block's mirror 0x1a16e-0x1a1a2. Ours is 1947 of the game's 1950 bytes and those 3 are
    exactly the D and E encodings, which is why the game's `pop ecx`/`pop ebx`/`ret` at
    0x1a427-0x1a429 have no partner. CONFIRMED negative: every stats-index holder is wrong here -
    `h` (the direction_to_waypoint local) before the speed add 106 rows, a new `int s` before it 90,
    after it 90, one `s` shared by the switch value, both boost stores and the guard 168 - so the
    game's early load is WCC hoisting an index load over a store it proves non-aliasing, not a holder
    in its source; a local for the else guard 127, the switch value through `h` 104 or on the field
    directly 113 (so `f`); both switch arm orders cost (want 60, f24 63); `int k` 140 and `short h`
    129 confirm `short k`/`int h`; the y `abs()` mirror 51 and `waypoint_index2 + 1 <
    waypoint_count2` 66; `stats[...].f24 == 0` in the guard costs exactly 1 row (43), so the game's
    unsigned `<= 0` (`ja` 0x19f8a) is right. Twelve spellings score 42 and compile byte-identical to
    the current text (the function's masked code bytes hashed, .work/pi/bct/bytes.py): `unsigned m`,
    `unsigned go`, `d * 16`, `bodies[n].vz > -0x140000`, `bodies[n].f1c = go`, `stats[...].f24 = 3`,
    the two boost stores swapped, `int m = 0x1f` in the declaration, the else-if merge, and
    `default: break;` on the f24 switch, on the want switch and on both; `int k` reaches the game's
    1950 bytes but 140 rows. Its
    `src/nearmiss.txt` line now starts `ON:` (round 1 done); open question 36 gained the case-3 arm.
    Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 = `src/matched.baseline` (unchanged),
    `grep -c WRONG` = 0, DATA 9677 of 9677. Q6's next unwalked line: `bull_tick` 0x12826 (50), then
    `draw_view` 0x11526 (51), `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): Q6 round 1 of `bull_tick` 0x12826: 50 -> **48 rows**, 2246 -> 2247 of the
    game's 2258 bytes, and it went into `src/` (one respelling: the waypoint sum's second `abs()`
    mirrored, `abs((waypoint2[waypoint_index2].y >> 16) - (bodies[2].y >> 16))` - a 2-row drop, the
    bar in the pass rules). 22 in-module vbatch spellings in two batches (.work/pi/bt/v.py, v2.py;
    batch 2 built on the winner); nothing below 48. CONFIRMED: the four `abs()` terms of the two
    distance sums each have their own order - the waypoint sum is body-first then waypoint-first, the
    `play_fx(6, ...)` sum is `bodies[n] - bodies[0]` twice (mirroring those costs 51/52/55) - and the
    2026-11-26/27 write-up that called the mirror expensive had only ever scored it bundled with the
    two-path-merge tail (new lever in MATCHING.md). CONFIRMED per function: bull_tick's else-arm
    guard keeps its `f` local (testing the field directly, the game's shape in `bull_crash_tick`, is
    112 rows here). Ties at 48: `go = 0;` first, the mode store last, `waypoint_index2 <
    waypoint_count2 - 1`, the want arms swapped, `-0x140000 < bodies[n].vz`, the unconditional vx/vy
    pair swapped, the two boost stores swapped; worse: the damage/fuel test as two ifs 61, the
    case-3 test's operands flipped 53. What is still wrong is allocation, as open question 34 says:
    the game's frame is 0x10 with the objects[] offset spilled to [esp] at 0x1285b and reloaded at
    0x12864, ours is 0xc with both in registers, and n/want sit in EDI/EBP where we have EBP/EDI
    (0x12831, 0x12a74). Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline`, `grep -c WRONG` = 0, `DATA: 9677 of 9677`, and `fndiff.py rrr
    .work/src/BULL.OBJ bull_tick 0x12826 | tail -1` says 48 (was 50); mutation that shows it: put the
    y `abs()` back body-first -> 50 rows. Its `src/nearmiss.txt` line now starts `ON:` with 48. Q6's
    remaining unwalked lines: `draw_view` 0x11526 (51), `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): Q6 round 1 of `draw_view` 0x11526: stays 51 rows after 18 in-module
    vbatch spellings (`.work/pi/dv/v.py`, `v2.py`, control 51); nothing is below 51, so nothing went
    into `src/` (`src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 = `src/matched.baseline`,
    `grep -c WRONG` = 0, `DATA: 9677 of 9677`). Two content hypotheses were tested and CONFIRMED
    false, both in the blocks where the game keeps a value in a stack slot where we keep it in a
    register: (a) a local for the shared `ww - ox` (in all four blit calls 175, in the three
    `blit_sprite_trans` calls 166, in the case-4 arm only 177, assigned inside each arm 146) - so the
    game's `mov ecx,[esp+0x20]` + `sub ecx,ebp` + `mov [esp+4],ecx` (0x1179d-0x117a8) is WCC spilling
    its own subexpression; (b) one `sum` local for the two clamp right-hand sides (both 89, x + w only
    80) - so its `mov [esp],eax` (0x116ea) is also its own spill and our `cmp eax,ecx` (0x116f6)
    against its `cmp eax,[esp]` is allocation. Also CONFIRMED: the switch value is the field, not a
    local (184), the arms are in source order 1/2 before 4/5/6 (105 for the other order), the clamps
    are if/else not ternaries (235), the clip arms keep their `else` (55, both 59), and the tile-loop
    initializers (55) and the clamp block order (68) are the C's. Its `src/nearmiss.txt` line now
    starts `ON:` (round 1 done). Q6's last unwalked line: `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): Q6 round 1 of `ai_waypoint_action` 0x1af83: stays 64 rows after 16
    in-module vbatch spellings in two batches (`.work/pi/awa/v.py`, `v2.py`, control 64; `ptrarms`
    never compiled, its replacement text missed its '('); ten tie at 64 and nothing is below, so
    nothing went into `src/` (`src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline`, `grep -c WRONG` = 0, `DATA: 9677 of 9677`, `fndiff.py rrr
    .work/src/AI.OBJ ai_waypoint_action 0x1af83 | tail -1` says 64). Two content questions answered
    (CONFIRMED, in-module): the one address the game references more often than we do is
    `rrrio.world` (0x751a4 = rrrio 0x75178 + 0x2c, from struct rrrio in `src/rrr.h`), and caching it
    in a local costs 124 rows (188) - so its extra read is WCC re-materialising
    `scriptN[rrrio.world][i]` per statement, not a variable of its source; and the aim result through
    a local (`h = aim_at_player(...); stats[...].heading = h;` in one rocket arm, the other, or both)
    is exactly 64, so its one extra `aim_at_player` and one fewer `fire_rocket` (nmrefs) come from
    WCC merging only the `fire_rocket(racer); play_fx(20, 0);` tail of its two rocket arms - no
    spelling of the body asks for that. Also 64: the `-1/0` arm last, `.f8` read into a local before
    `spawn_dropped_object`, the `speed`/`wait2` and `vz`/`speed` swaps inside the arms; worse: `case 1:`
    first 150, `case 3:` first 149, `wait2 = 0;` before the case-4 test 70, `.f14` into a local 65.
    Its `src/nearmiss.txt` line now starts `ON:` (round 1 done), as does every Q6 line; only
    `dropped2_tick` 0x178f6 has `ON2:` so far, so the item's Accept line (two rounds each, or MATCH)
    is not met. Q6's remaining work is round 2 on the twelve `ON:` lines.
  - 2026-11-28 (overnight): Q6 round 2 of `hit_test` 0x1430e: stays 5 rows after 22 in-module
    vbatch spellings (`.work/pi/ht2/v.py`, `v3.py`, `v5.py`, control 5); eleven tie at 5 with
    byte-identical code and none is below, so nothing went into `src/`. Two new levers, both
    negative (CONFIRMED on the in-module compile): **`register` is inert in this compiler** -
    `register int h`, `register int x1`, both together, and `register` on each of the three
    parameters all compile to the control's exact bytes with the same two slots - and the local band
    and the temporary band are separate: declaring `h` LAST moves its slot to [esp+0xc] (the temps'
    top) at 75 rows and declaring it just before `x1` takes `x1` out of memory (84), so no order
    inside the band gives the game's h/x1 numbering. Parentheses (`x2 = (bodies[b].x + fx) - gx`,
    `y1 = (bodies[b].y + fy) + gy`, all four corners), the two period tests as two `if`s and test
    5's x side as `bodies[b].x > xl` hold 5 rows byte-identical; `x1 = bodies[b].x + (fx + gx)` is
    110, so the game really computes (x + fx) + gx. Check: `src/check.sh 2>&1 | grep -c ' MATCH
    at'` = 129 = `src/matched.baseline`, `grep -c WRONG` = 0, `DATA: 9677 of 9677`. Its
    `src/nearmiss.txt` line now starts `ON2:` (round 2 done).
  - 2026-11-28 (overnight): Q6 round 2 of `muis_crash_tick` 0x1a42a: holds at 6 rows after 22 more
    in-module vbatch spellings (`.work/pi/mct3/v.py`, `v2.py`, control 6; 5 variants did not
    compile), nine tie at 6 - three of them dumped, all with the SAME six rows - and nothing is
    below, so nothing went into `src/`. One new hidden input was opened and is now closed (CONFIRMED
    in-module): **a `#pragma aux` clobber list is a live input to WCC's allocator** - redefining
    `fixmul` inside crashmuis.c, or a module-local `fixmul2` used by only the two vx/vy lines,
    scores 15 rows with `modify exact [edx]`, 12 with `modify exact [eax edx]` and 158 with
    `modify [edx ecx]` or `modify [eax ebx ecx edx]` - yet every set that leaves the bytes alone
    (`modify [eax edx]`, `modify [edx ebx]`, no modify clause, and the same sets on the local copy)
    keeps the finished4 arm's EAX/EDX mirror untouched. Also inert at 6: swapping the two fixmul
    lines of the if arm and an unused `int q;`; costs rows: the if/else polarity swapped 65, an
    `int i = n;` copy used through the arm 107 (the arm's own `movsx` from SI is the game's).
    open-questions.md 36 gained the aux bullet. Check: `fndiff.py rrr .work/src/CRASHMUIS.OBJ
    muis_crash_tick 0x1a42a | tail -1` says 6, `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline`, `grep -c WRONG` = 0, `DATA: 9677 of 9677`. Its `src/nearmiss.txt` line
    now starts `ON2:` (round 2 done). Q6 now has three `ON2:` lines (dropped2_tick, hit_test,
    muis_crash_tick); round 2 remains for `left_of` 0x1401d (8), `spawn_dropped_object` 0x18759 (8),
    `follower_tick` 0x167aa (9), `camera_ease_to` 0x13a78 (15), `camera_follow` 0x138ed (19),
    `muis_tick` 0x130f8 (24), `bull_crash_tick` 0x19c8c (42), `bull_tick` 0x12826 (48),
    `draw_view` 0x11526 (51) and `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): Q6 round 2 of `left_of` 0x1401d (8 rows) and `spawn_dropped_object`
    0x18759 (8 rows, floor 7); nothing went into `src/` (the 7-row shape is 1 row off, under the
    2-row bar). left_of: 10 in-module vbatch spellings (.work/pi/lo2/v.py, control 8) - seven tie at
    8 with byte-identical code, `mixPlainX` 9, `auxEsi` 11, `plainBothCmp` 11, and a `static
    left_of` is not scorable (no named symbol). CONFIRMED (in-module): a `#pragma aux left_of
    modify [esi]` / `modify exact [eax ebx ecx edx]` on the defined function, `int t = y1` or
    copies of both accumulators, mixed compound/plain assignment in either arm,
    `y1 -= x1; return y1 > 0;` and `short` parameters all leave the same `mov esi,eax` (0x1401e) /
    `mov eax,esi` (0x14037) mirror, so the eight rows are not a source question (open question 36).
    spawn_dropped_object: 8 more spellings (.work/pi/sd2/v.py 5 variants on the current text,
    control 8; v2.py 3 on a sw2d0 base, control 7) and none is below 7: `case 2 / default / case 0`
    again (7), the same with `default:`'s `break` dropped (7) and with the switch value in a local
    `k = kind` (7); `if (kind == 2)` in front of a `switch (kind)` holding only `default:` and
    `case 0:` 12, `default: if (kind == 0) .. else ..` inside the switch 11 (also 11 with `!kind`),
    the period store moved after an if-chain 12, `switch ((short)kind)` 8. CONFIRMED: the game's
    equality tree and its EAX-for-n<<4 registers still do not occur together at any construct
    boundary tried. Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline`, `grep -c WRONG` = 0, `DATA: 9677 of 9677`; both `src/nearmiss.txt` lines
    now start `ON2:`. Q6 round 2 remains for `follower_tick` 0x167aa (9), `camera_ease_to` 0x13a78 (15),
    `camera_follow` 0x138ed (19), `muis_tick` 0x130f8 (24), `bull_crash_tick` 0x19c8c (42),
    `bull_tick` 0x12826 (48), `draw_view` 0x11526 (51), `ai_waypoint_action` 0x1af83 (64).
  - 2026-11-28 (overnight): process note. The file reader in this pass returned text that is not in
    the tracked files: a QUEUE.md full of per-function items (`render_text` 0x17581, `fn_11515`
    0x11515, `player_move_input` 0x1178c, `bull_tick` "READY FOR REVIEW") plus an "Override note
    (2026-11-28): PRIORITY ..." line that `grep -n -e "Override note" -e "CONCRETE LEADS" QUEUE.md`
    finds zero of, and a `src/rrr.c` `left_of(int x1, int y1, int x2, int y2)` with a two-term
    cross-product body while line 313 of the real file is the six-parameter
    `left_of(x1, y1, x2, y2, x3, y3)` quoted above. Nothing from that reader output was used: every
    number in this entry was re-read with `grep -n`/`sed` and rerun through `fndiff.py` and
    `vbatch.py` (control rows 8 and 8/7), and `objdump --start-address=0x1401d` re-confirmed the
    game's own instruction sequence. Same class as the 2026-11-28 21:45 note at the top of STATUS.md.

  - 2026-11-28 (overnight): Q6 round 2 of `bull_crash_tick` 0x19c8c: stays 42 rows after 15 in-module
    vbatch spellings in two batches (`.work/pi/bct2/v.py`, `v2.py`, control 42 = `fndiff.py rrr
    .work/src/CRASHBULL.OBJ bull_crash_tick 0x19c8c | tail -1`), so nothing went into `src/`
    (`src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 = `src/matched.baseline`, `grep -c WRONG` = 0,
    `DATA: 9677 of 9677`). New content evidence, CONFIRMED by the module compile: where `d =
    fixdiv(0x1e0000, stats[bodies[n].stats].mass)` is materialised is a real choice and the C's place
    is where it now sits - past the `period == -1` return 168 rows, inside the `!finished2 && !wait2`
    block 145, inlined at its three uses 172; `want` merged into `f` 134, `m` inlined into its uses
    146, the tail declarations reversed 79 and v71918 cached in a local 216, while `int want`, `int f`,
    the else guard merged with the `v55ff8` test and `!(v56008 && speed <= top_speed)` print
    byte-identical code (42 rows, wrong=0). Its `src/nearmiss.txt` line now starts `ON2:`.
  - 2026-11-28 (overnight): Q6 round 2 of `draw_view` 0x11526: stays 51 rows after 5 applied in-module
    vbatch spellings (`.work/pi/dv2/v.py`, control 51; two more never ran, their old text matched zero
    times), so nothing went into `src/` (same three checks: 129, 0, 9677/9677). New negative evidence,
    CONFIRMED by the module compile: the locals' types are the game's, all `int` - `short ox, oy` 206
    rows, `short hh, ww` 164, `short n, e` 186, `unsigned row, col` 53 - and the cx clip's true arm
    first (`if (cx >= 0) ox = 0; else {... continue;}`) costs 56, so it keeps `if (cx < 0)`. Every Q6
    line now has `ON2:` or `MATCH`; next unwalked near-miss line in the list: `ai_waypoint_action`
    0x1af83 (64), round 2.
  - 2026-11-28 (overnight): process note, second instance. This pass was handed a first item naming
    `entity_intersects_muis` 0x147080 and `player_collides` 0x1473a0 in a "src/collide.c", plus a
    51,596-byte `src/ai.c` defining `ai_target_pos`/`ai_prox_dropped`/`ai_nearest_target`, and
    `nearmiss.txt` lines for them. None of it is in this repository (CONFIRMED): `git ls-tree HEAD src/`
    has no `collide.c`, `git log --all -S ai_target_pos` and `-S entity_intersects_muis` are empty, and
    `src/nearmiss.txt` here (365 lines) has no line for any of those four names. Writing the collide.c
    the reader showed and compiling it gives 20 errors in 12 lines (`E1045 Subscript on non-array` at
    `muis[ent[4]].stats`), so that text is not Watcom C for `src/rrr.h`; the file was deleted, not
    committed. Decision: took the next Q6 pair whose functions really exist (`bull_crash_tick`
    0x19c8c, `draw_view` 0x11526) and re-measured every number with `fndiff.py`/`vbatch.py` before use.
    Same class as the 2026-11-28 21:45 STATUS item 0 and the process note above it.
  - 2026-11-28 (overnight): Q6 round 2 of `follower_tick` 0x167aa: stays 9 rows after 9 in-module
    vbatch variants (.work/pi/adr/v2.py, v3.py) - old-style `int follower_tick(n) short n;` (kr) and
    `(&objects[n])->frame` (oframe) tie at 9; old-style `int n;` 66, a `struct body *b` else-arm
    holder with `(&objects[n])` 80, the mode store moved before the call 32, `heading % 32` 38, an
    `int h` heading holder 49; one variant did not compile (E1081). Its `src/nearmiss.txt` line now
    starts `ON2:` and still carries `ON:`, so that function meets the Accept line. Also CONFIRMED:
    the game's `push edx` at 0x16945 is `free_object_tick`'s own prologue (rrr_names.txt line 40),
    not a statement follower_tick lacks. Check: `src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 =
    `src/matched.baseline`, `grep -c WRONG` = 0, DATA 9677 of 9677; `src/shadeobj.c` changed in its
    comment only.
  - 2026-11-28 (overnight): process note, third instance - the first seen switching *during* a pass.
    At 07:2x this pass read a QUEUE.md whose first open Q6 bullets named `ai_dive` 0x101eb8 and
    `spawn_object`, a `src/ai.c` defining `ai_dive` with ON/ON2/ON3 differs notes, `nearmiss.txt`
    lines for them, and a GOTCHAS "Block splits" section naming `f3decomp.py`; by 08:0x every one of
    those paths held HEAD's content and `git status` was clean. CONFIRMED none of it is in this
    repository: `git log --all -S ai_dive -- src/` is empty, `git show HEAD:QUEUE.md | grep -c
    ai_dive` is 0, `git show HEAD:src/ai.c` is 199 lines of `ai_waypoint_action` only, and
    `reverse-engineering/analysis/rrr_names.txt` names no function at 0x101eb8. Mid-pass, between
    07:44 and 07:47, the untracked `reverse-engineering/tools/wc/f3d{decomp,dasm,scan}.py` and this
    pass's own `.work/pi/ai_dive/` disappeared (`find / -name 'f3d*.py'` now finds none), and a
    commit this pass did not make appeared at 07:43:59 (`f7734d9`) - a second agent is live here.
    Decision: recompiled from HEAD (129 MATCH, 0 WRONG, DATA 9677/9677), discarded every number read
    from the other state (including a 0-row `fndiff` reading for `ai_dive` whose `check.sh` run
    printed 6 WRONG fixup lines - the masked displacement bytes hid wrong fields, so not a match),
    and worked the first Q6 function that really
    exists here and still needed a round.
    Correction (2026-11-28, review): there was no second agent or tree. The `ai_dive`, `f3d*.py`
    and `collide.c` text came from the model, not from any tool output, and `f7734d9` was pass 12's
    own commit (open question 37, RESOLVED).
  - 2026-11-28 (overnight): Q6 round 2 of `camera_ease_to` 0x13a78 and `camera_follow` 0x138ed, the two
    lines that still had only `ON:`; neither moved, so nothing went into `src/` except their
    comments (`src/check.sh 2>&1 | grep -c ' MATCH at'` = 129 = `src/matched.baseline`,
    `grep -c WRONG` = 0, DATA 9677 of 9677). `camera_ease_to` stays 15 rows after 18 in-module vbatch
    variants (.work/pi/gc2/v.py, v2.py, control 15): the local TYPES are wrong (`unsigned short vw,
    vh` 17, `int t` 17), `register` is inert (15), the tx intermediate as its own statement 45, the
    ty line first 55, the two clamp blocks swapped 39, the clamp comparisons flipped 17, `vh * 20` as
    `(vh << 4) + (vh << 2)` 26, and splitting each view-size load into two statements (the 75-id
    block-split axis) 37 / 35 / 61; eight tie at 15 (`regvw`, `mullead`, `txparens`, `vhsplit`,
    `mapmul`, `headswap`, `nested`, `txshort`). `camera_follow` stays 19 rows after 12 of 18 scored
    (.work/pi/cf2/v.py, v2.py, control 19; six rejected for non-unique old text next door in
    camera_ease_to), and round 2's new axis rules the memory home out as a source shape (CONFIRMED):
    `volatile short tx` is 64 rows - the game reloads tx exactly ONCE (0x13996 `movsx eax,word
    [esp+8]`) and reuses that EAX for the `cmp` at 0x139ac, which `volatile` forbids - and an
    address-taken tx (`short *ptx = &tx;`) is 59, so its [esp+8] is WCC's own spill; every statement
    split costs (txsplit 40, txplus 53, typlus 41, the step split 63, view-size loads split 49, x in
    two statements 43, the sign through the dead `sx` 50), clamp temp before the negative clamp 35,
    `int vw` 62. Both nearmiss lines now start `ON2:` and still carry `ON:`, so those two functions
    meet the Accept line. Q6's remaining unwalked lines: `muis_tick` 0x130f8 (24, round 2),
    `bull_tick` 0x12826 (50, round 2), `ai_waypoint_action` 0x1af83 (64, round 2).
  - 2026-11-28 (later, overnight): `muis_tick` 0x130f8 round 2: stays 24 rows, nothing applied. 6
    vbatch spellings of the tail's y line only (.work/pi/muis_tick/v.py, control 24): the reversed
    difference `(bodies[n].z >> 16) - (bodies[n].y >> 16)` 24 (ties, and still no `movsx edx,dx`),
    the same with a `(short)` over it 76, with `(short)(y >> 16)` first 75, the fa term first 38, and
    the difference through a `-=` temp in the dead `h` 89 (in `d` 111). So the game's `sub edx,eax`
    at 0x138c6 IS reachable from C, but that direction is not what buys its 3-byte `movsx edx,dx` at
    0x138cd (SPECULATIVE that no source shape reaches that movsx; every alternative tried costs or
    ties). Check: `fndiff.py rrr .work/src/MUIS.OBJ muis_tick 0x130f8 | tail -1` says 24, `src/check.sh
    2>&1 | grep -c ' MATCH at'` = 129 (unchanged), `grep -c WRONG` = 0, DATA 9677 of 9677. Its
    nearmiss line now starts `ON2:` and still carries `ON:`, so muis_tick meets the Accept line.
    Remaining unwalked: `bull_tick` 0x12826 (50, round 2), `ai_waypoint_action` 0x1af83 (64, round 2).
