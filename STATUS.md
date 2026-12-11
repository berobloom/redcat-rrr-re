# STATUS

Short: where the project stands, and what is next. History is in git; no diary.

## State

- Executables: RRR, REKEN, RRRMENU, INTRO: bound DOS/4GW LE, Watcom C/C++ **10.5**, `-3r -s -ox`
  (research/discoveries.md "Executables"; MATCHING.md). REKEN carries Watcom debug info naming its
  modules (not decoded beyond the module list).
- **Matching decompilation of RRR.EXE:** `src/` (`rrr.h`, `new2io.c`, `order.c`, `rrr.c` for the modules not split yet), checked by `src/check.sh`; the count is in
  `src/matched.baseline`, the numbers in `PROGRESS.md` / `docs/RRRPROGRESS.HTML`. The game's own C is
  0x10010-0x1B915; the libraries after it are not identified beyond Watcom's clib and math library.
- Toolchain: the game's compiler is Watcom C/C++ **10.6** (clib fingerprint, discoveries
  "Executables"): `.work/watcom/dos/C106/WATCOM` (`WC=... src/check.sh`); `.work/watcom/dos/C/WATCOM`
  holds 10.5 and generates identical segments for `src/` (`tools/wc/segcmp.py`). Wine
  (reverse-engineering/watcom.md).
- The port (`port/`) plays the whole round; it is a new engine, not built from `src/`.

## Next

0. **DONE 2026-12-11, differently: no LatePick under -3r; `givereg.py` built instead.** The
   paper's LatePick is LdStAlloc's rover (x86ldstr.c), and 10.5's LdStAlloc 0x6c81c returns at once
   for CPU level 3 (CONFIRMED, open question 38). The register CHOICE per conflict is now visible and
   forceable: reverse-engineering/tools/wc/givereg.py (GiveBestReg 0x61508, MATCHING.md section 9).
   camera_ease_to: 199 single forces, none below 3. Original plan kept below for the record.
   Was: **LATER (asked 2026-12-11): build a LatePick oracle for wcc386 10.5** (open question 38). The
   allocator work so far forces only ConfBefore (regorder.py, regswap.py); the 2026 Watcom 10.6
   paper (MATCHING.md section 9) has a second register chooser, a round-robin cursor in the load
   transformer, and its "Oracle" forces ConfBefore, TempAllocBefore AND ScheduleIns. Steps:
   1. Find the load transformer's register pick in Open Watcom's cg source (.work/owgit, bld/cg;
      start from the code that picks a register for a folded/unfolded load and for `setcc`
      results), then the same routine in the 10.5 image by its call pattern (as ConfBefore
      0x619CF/0x61AA2 was found).
   2. Add a hook to wccemu.py that logs every pick (function, instruction, width, register) and can
      override the Nth pick, like regorder.py's order override; a tool `latepick.py SRC FUNC
      [--force N=REG ...]` printing the log and fndiff rows.
   3. Run it on camera_ease_to 0x13a78 (rows 0x13ab8-0x13ac5) and bull_crash_tick 0x19c8c (row
      0x19f82). If forcing one pick gives 0 rows, try the paper's levers aimed at that pick: an if
      block duplicated into two identical branches, a neutral `p += s ^ s`, placed before it.
   4. Then try the same on the remaining ties nothing else reached (follower_tick, muis_tick,
      the library ones in src/nearmiss.txt). Write the results down either way.
   Also not yet looked at: the paper's MIT toolkit (Zenodo 10.5281/zenodo.24355304) - read before
   running anything from it.

0. **2026-12-10 (night): follower_tick 0x167aa 9 -> 7 rows, and the 7 are one register tie.** Head
   solved with a dead store `t = n << 4;` before the call (CSE keeps its shl, so n << 4 is computed
   before the call as in the game; MATCHING.md "A dead store moves a computation earlier"). Found by
   generating 1350 head shapes and counting random OW orders per shape (tools/ow/owprefix.py). The
   permuter then found the animset/x holders (17 -> 7). regswap: exchanging sort-1 conflicts 41 and
   53 (savings 2 each) gives 0 rows. NEXT: a spelling that flips that tie (25 single rewrites hold 7;
   permuter run .work/perm/follower_tick.7 from 7). Open question 28.
   Later: the tie is the `a = &animset[objects[n].anim]` index/base pair (temp t74 vs t56). The
   2 h permuter run reached 4 rows only with a no-op `stats[bodies[t].stats].damage += 0;` in the
   error branch (not committed: no-one writes that); at 4 rows every zero exchange moves that one
   animset temp earlier in sort 1. NEXT: a natural spelling that gives that temp one more use or
   moves it up the Shell sort (details in src/nearmiss.txt).

0. **2026-12-10 (evening): left_of 0x1401d MATCH - baseline 477 -> 478.** `d` (= x3 - x2) reused for the
   result: savings 4 > x1's 3. Found with forced allocation orders in the instrumented OW 2.0
   (tools/ow/owsweep.py, now sampling instead of truncating) and a natural-compile sweep of
   variable-reuse shapes. The same route should work for the other "register mirror" near misses
   where OW 2.0 compiles like 10.5: forced orders first, then the savings the hitting orders need.

0. **2026-12-10: spawn_dropped_object 0x18759 MATCH - baseline 476 -> 477 (134 of 147).** The
   if/else-if chain (11 rows) was ONE savings-5 register tie: regswap --all-pairs on the chain
   (not the switch, where it had said "not ties") gave 0 rows for t6/t5. The tie flips on
   `bodies[n].y = bodies[racer].y + fixmul(...)`, a commutative reorder of a later line.
   Mutation: y back to `fixmul(...) + bodies[racer].y` = 11 rows. Lever in MATCHING.md. NEXT for
   the other near misses: regswap --all-pairs on the spelling with the game's control flow, then
   sweep commutative reorders across the whole function if a tie shows.
   left_of 0x1401d took that route the same day and it is NOT a tie: regorder.py (new) finds no
   allocation order that matches (floor 6, then 4 in ten separated-product basins), ~180
   spellings and a 13,540-iteration permuter run stay at 8. What's left is the game's
   copy-then-imul (`mov eax,esi; imul eax,ebx`); src/nearmiss.txt has the full list.
   Later the same day the allocator was traced in the instrumented OW 2.0 (now with an IR dump and
   a forced-order switch, tools/ow/): 29 shapes x 40,320 orders, no exact hit, so it is the IR,
   not the order. NEXT for left_of: a shape that keeps EAX busy while `y3 - y2` is live; the
   reasoning is in its nearmiss entry. tools/ow/owsweep.py makes each guess a 25 s test.

0. **2026-12-09 (evening): the instrumented Open Watcom build - where it stands.** Goal (open
   question 36): see WCC's register allocator's decisions instead of guessing spellings. Done:
   - `.work/owgit` = clone of open-watcom/open-watcom-v2 master (OW 2.0 beta), full history
     fetched. It BUILDS on this host (`OWTOOLS=GCC ./build.sh`; the build always dies at the end
     on `bld/browser/nt386` - a docs step wanting DOSBox - everything needed is built before
     that). Working compiler: `.work/owgit/bld/cc/386/linuxx64/binbuild/wcc386.exe`, run it as
     `WATCOM=.work/owgit/fakeinst wcc386.exe -bt=dos -3r -s -ox -i=$PWD/.work/owgit/bld/hdr/dos/h`
     (fakeinst/h -> bld/hdr/dos/h; the -i is needed for <dos.h> & co). Local patches to make it
     build: `build/mif/local.mif` (drop -Werror=implicit-function-declaration), `coffimpl.c`
     (+ctype.h), and see below.
   - FIDELITY MEASURED, and it is not a proxy: `.work/owtest.sh` compiles all 49 src modules with
     it and scores with objmatch: **79 of the 476 MATCH, 0 WRONG**. `left_of` comes out
     byte-identical to 10.6 and follower_tick's head tie reproduces exactly, but follower_tick
     overall drifts 68 rows (2.0 emits `imul reg,reg,const` and `cmp mem,imm` where 10.6 does
     mov/shl/add and movsx/cmp). So its dumps model 2.0, not the game's compiler - usable only
     where a function's 2.0 output is verified equal to 10.6's, and every conclusion still goes
     through the real 10.6 (vbatch).
   - Era hunt closed: the repo's first commit (6b9cb44389, 2002-05-15, worktree at `.work/ow2002`)
     IS the 10.6 era, but that tree has no Linux bootstrap (no posmake; only NT makefiles) -
     building it is a swamp. Tags start 2020-09. Dropped.
   - The instrumentation itself: `bld/cg/c/regalloc.c` patched - GiveBestReg dumps each candidate
     (register, TooGreedy verdict, CountRegMoves saves, in-GivenRegisters) and the chosen one;
     AssignConflicts dumps the sorted conflict graph with savings (DumpConflicts, dumpconf.c).
   - **2026-12-09 (later): the rebuild is DONE and the dumps read.** Two blockers fixed: (1)
     `bld/cg/c/dumpsc.c:79` - `struct score_info` renamed the member, `index_reg` -> `reg_index`
     (scutil.c assigns `reg_name->r.reg_index = i` and `ScoreList[i]`, so the index is valid);
     (2) a second, upstream blocker one step later: `bld/cg/c/echoapi.c` fails the release build -
     its prototypes live behind `#ifdef DEVBUILD` in echoapi.h, so `-DNDEBUG` + `-px`
     (Check_global_prototype) emits 19 W131 warnings and `-we` (warnings_cause_bad_exit,
     ccmain.c) exits 1 without writing the obj. Fix in `build/mif/local.mif`:
     `extra_c_flags_f_echoapi = -wcd=131` guarded by `!ifdef __WATCOM_TOOLS__` (the numeric id;
     `-wcd=W131` does not parse, and the GCC host builds choke on the flag). After that
     `./build.sh` runs to the usual final docs failure (wgml wants DOSBox) with everything built.
     Dumps go to stdout; the compiler is `.work/owgit/bld/cc/386/linuxx64/binbuild/wcc386.exe`
     (rebuilt 16:42). Caveat confirmed the hard way: on `muis_crash_tick` 0x1a42a the standalone
     S.C compiles to 1685 B / 431 rows under 2.0 (vs 1876/6 under 10.6) - far outside the
     "2.0 == 10.6" window, so for this function the dump only motivates hypotheses; the 10.6
     vbatch/permuter verdicts stay the evidence. Two more permuter runs on it finished 2026-12-09
     (~12,460 and ~10,550 iterations, .work/perm/muis_crash_tick.2/.3): nothing below the base 6,
     so src/nearmiss.txt now records round 3 and calls 6 LIKELY the floor for this text.
     NEXT: the follower_tick S2.C dump reading this item was for is still unwalked.

0. **2026-12-09: init_objects 0x148db MATCH - baseline 475 -> 476.** The 2-row MUIS tie was a
   basic-block boundary (`do { } while (0);` after objects[4].period, decomp-permuter) and the 10
   fixup WRONGs the player block's field order: damage stores last, with `stats[b].f24 = 0;` after
   it - a same-base store kills WCC's scoreboard entry (scinfo.c ScoreStomp) so the damage test
   reloads from memory as the game does (open question 35 RESOLVED, MATCHING.md "Scoreboard
   stomp"). Mutations: no f24 line = 1620 B, no do-while = 2 rows.

0. **2026-12-05 (night): the newly named library functions are all written - baseline 344 -> 466,
   DATA 13678 -> 21917.** The list below is done, one commit a module: easy.c fast_snd_init, rcobj.c,
   rcimgret.c, fileio.c (WINLIB and the new SOUNDLIB sfileio.c), mouse.c, rctools.c (29),
   rcascii.c (whole module, 34 of 34, _DATA defined), rcpcx.c (22 of 24), and the new
   src/lib/smacker.c (24 of 24, CONST and _DATA identical). Writing each module's missing functions
   also fixed four earlier LAYOUT near misses (buffer_printf, pixel_write_text, and the shared
   epilogues). Names for every new function and for the modules' globals are in rrr_names.txt, from
   RKLEUR/topo (CONFIRMED where the order and layout agree). Near misses left from this work:
   read_pcx_line (5 rows) and read_pcx_line2 (3), the byte register of the run test (AH against DL);
   xvga_src_fseek/snd_src_fseek, g_fg_mouse_set, yn_message (src/nearmiss.txt). Gates: 466 MATCH =
   baseline, 0 WRONG, DATA 21917 = data.baseline.
   Then the library rows that were left (466 -> 473, DATA 21917 -> 22269): fatal_exit
   (src's rc_error, topo's stdlib.c), mod_reset_ouput_buffer / do_nothing / mod_init_effects (REKEN's
   SOUNDLIB; do_nothing's byte also made do_cut MATCH), get_cd_drive and locate_cd_rom (src's
   cd_check; RKLEUR/topo/REKEN filepath.c). stdlib.c and filepath.c now have their _DATA in the C.
   What rrr_libmap still calls `unknown` is clib (clock, __get_errno_ptr), labels inside written
   functions (mix_irq), and 1-20-byte alignment gaps: no Davilex library function is left unwritten.
   **Next:** RRR's own C.

0. **2026-12-05 (evening): sibling Davilex titles (research/discoveries.md "Sibling Davilex
   titles").** Kleurboek's RKLEUR.EXE and Stedentocht's topo.exe carry Watcom debug info. They are
   evidence for RRR only: names and modules, never code to rebuild. Done: libmap.py uses them
   (davilex-diff 14,975 -> 3,239 B, unknown 8,035 -> 1,337 B); 176 new names and 20 renames from
   byte matches; 27 renames of RRR's own C by similarity (`tools/simnames.py`, confidence in each
   rrr_names.txt comment); written and matched: next_tick 0x35614 (automato.c 6/6), stop_mod
   0x3a511, do_exit_proc 0x1be41; written as a near miss: load_button_pcc 0x2de85 (9 rows), which put
   rcbutton.c's CONST in place (DATA 12517 -> 13678). Gates: 344 MATCH = baseline, 0 WRONG, DATA
   13678 = data.baseline.
   **Next: write the rest of the newly named library functions, module by module in address order**
   (names and sizes in rrr_libmap.tsv rows with evidence rkleur/topo): easy.c fast_snd_init 0x20b80
   (351 B, not written yet; byte-identical to RKLEUR's and topo's), rcobj.c (4, 1,738 B),
   rcimgret.c (3, 1,355 B), fileio.c (7, 1,396 B), mouse.c (9, 1,503 B), rctools.c (13, 1,992 B),
   rcascii.c (9, 2,296 B), rcpcx.c (14, 2,492 B), smacker.c wrapper (15, 4,284 B). Writing a module's
   missing functions also puts its CONST in place, as rcbutton.c showed.

0. **2026-12-05 (later): option sweep + sndbuf content pass - baseline 339 -> 341.** `same_pagep`
   0x1d060 MATCH (an address-taken `end`) and `claim_snd_file` 0x1e65c MATCH (assignment inside the
   test). Both were pointed at by `tools/wc/optsweep.sh` (MATCHING.md "Option sweep"): `-oxa` matched
   or nearly matched them, while every module stays plain `-ox`. sndbuf.c content fixes read off the
   game's bytes: debugmsg was undeclared (register calls instead of cdecl), load_wave_file's 2nd/3rd
   arguments were swapped, get_vol_fx2 takes one argument, the load results are assigned inside the
   test, and the first arms' shapes were fixed. add_sound_fx 265 -> 62, add_stereo_sound_fx 232 -> 134,
   play_sound_fx 112 -> 27. What is left in all three is register residue (the game keeps file*36 in
   ECX; ours keeps `file` in EDI). Gates: 341 MATCH = baseline, 0 WRONG, DATA 12517. Next: the
   unwritten Davilex library code (Q7 group 4 / Q2), which also unblocks the LAYOUT near misses.

0. **2026-12-05: near-miss session - `init_mem_button` 0x2dcec 30 -> 0 MATCH (baseline 338 -> 339);
   `clear_repeats` 0x35524 SKIPped.** The win is `init_mem_button` (src/lib/rcbutton.c): two content
   fixes read off the bytes' shape - the case-4 animation arm's image index is a SHORT (`short n =
   ((short *)xvga_anims[b[i].u.id].tab)[b[i].anim * 2 + 1];`) read straight from
   `xvga_mem_images[n].bits/.w04/.w06` with no `img_rec *im` local, so WCC reloads the global per
   access as the game does instead of caching it; and the return tests `i == 0 ? 0x1f40 : 0` (the
   game's `test dx,dx; jne` with 0x1f40 in the fall-through; `i ? 0 : 0x1f40` gives the inverted `je`).
   244 -> 260 bytes = the game's size, 30 -> 0 rows. `add_sound_fx`'s apparent 265 -> 106 `si_local`
   CSE is a trap (493 bytes, 126 short of the game's 619, drops `push edi`) - recorded, not applied.
   `clear_repeats` (the first OPEN) is SKIPped after its 4th session: ~45 spellings, floor 7 under
   every one; its `push ecx`/`lea [edx+ecx]`/dead-`mov eax,edx` prologue is a WCC register-allocation
   artifact (the class of camera_follow/draw_view/hit_test). Gates: `src/check.sh` 339 MATCH =
   `src/matched.baseline`, 0 WRONG, DATA 12517; PROGRESS.md regenerated (game C 130/147, src/lib 209
   MATCH). The rest of the OPEN near misses are the same allocation class; the only ones with
   plausible real C left are the big first-draft sndbuf.c functions (add_stereo_sound_fx 232 rows,
   play_sound_fx 112).

0. **2026-11-29/30: QUEUE Q7, Davilex's libraries in `src/lib/`** (rules: MATCHING.md section 2).
   Done (MATCH/written): beep 7/7, pal 2/3, fileio 1/1, filepath 1/2, stdlib 6/6, rcimgret 4/4,
   rcobj 6/6, rcpcx 9/9, easy 1/1, notes 1/1, automato 4/5, support 5/5, tracker 0/2 (11 and 6 rows,
   WCC 10.6 const-folds the `short load = 1;` the game materialises twice), player 7/8 (setup_effect
   17 rows), audio 11/12 (mod_init_tables 1 byte), read 12/13 (fill_event 9 rows), commands 23/24
   (do_cut 1 byte: the alignment nop before set_extended's switch table) and sndbuf 7/9 written
   8/12 (claim_snd_file 6 rows, add_sound_fx 637/619 B, add_stereo_sound_fx 688/603 B,
   play_sound_fx 853/874 B). Groups 1-3 of Q7 are complete and marked READY FOR REVIEW (check:
   `src/check.sh 2>&1 | grep -c ' MATCH at'` = 240 = `src/matched.baseline`, `grep -c WRONG` = 0;
   every listed module written, every function MATCH or with a nearmiss line; `PROGRESS.md`'s
   "Davilex library functions in src/lib/" section lists them). Group 4: rcbutton.c is **written to
   the end, 9 of 9, 5 MATCH** (INIT_BUTTON_INDEX, free_active_buttons, activate_xvga_buttons_,
   ACTIVATE_BUTTONS, handle_buttons_; near misses init_mem_button 30 rows, load_index_button 13,
   SET_BUTTON 10, show_active_buttons 12), sndbuf 8/12, commands 23/24, read 12/13, audio 11/12,
   player 7/8, support 5/5, automato 4/5, notes 1/1, easy 1/1, rcpcx 9/9, rcobj 6/6, rcimgret 4/4,
   stdlib 6/6, filepath 1/2, fileio 1/1, pal 2/3, beep 7/7, tracker 0/2. `src/lib/` totals
   **111 MATCH, 17 near misses**; gates 240 = baseline, 0 WRONG, `DATA: 11582 of 12595` (baseline
   lowered 11822 -> 11582: rcbutton.c's CONST is now 1013 B with 779 agreeing, and the module's
   out-of-scope davilex-diff `load_mem_button` 0x2de85 owns the 148 B of literals that hold the rest
   in place - writing that function restores the segment and would let rcbutton.c link as itself, Q4).
   2026-12-03: **`src/lib/mouse.c` 7 of 7 MATCH** (rev_blt_char, xvga_check_mouse_buttons,
   g_bk_mouse_get/set, SET_MOUSE_ON/OFF, handle_mouse); gates **247** = baseline, 0 WRONG, DATA
   **11615** of 12628 = data.baseline; `src/lib/` 118 MATCH, 17 near misses. Its globals are
   extern, named in rrr_names.txt from REKEN's identical code (0x6040e = _xvga_mx, the column:
   MOUSEPOS stores INT 33h CX through it; open-questions.md, partly resolved).
   2026-12-03: **`src/lib/int9v2.c` 6 of 6 MATCH** on the first compile, with its _DATA (16 B at
   0x600dc) identical and its _BSS at 0x804c0: the whole module, so a candidate to link as itself
   (Q4). `keystate` 0x804c0 is WINLIB's `_mouse_keys` (rrr_names.txt). Gates **253** = baseline,
   0 WRONG, DATA **11631** = data.baseline; `src/lib/` 124 MATCH, 17 near misses.
   2026-12-03: **`src/lib/rcascii.c` 14 of 15 MATCH**; pixel_write_text_ 0x24dbe is LAYOUT (jumps into
   an out-of-scope function's epilogue). RAW_WN_SET carries a Davilex bug (side edges index with the
   top loop's `i`). Gates **267** = baseline, 0 WRONG, DATA **11634** = data.baseline; `src/lib/`
   138 MATCH, 18 near misses. Next in Q7's group-4 order: rctools.c (25, 3,503 B), dma6.c (53,
   7,672 B).
   2026-12-04: **`src/lib/rctools.c` 23 of 25 MATCH**; buffer_printf_ 0x201c0 is LAYOUT (exits into
   scr_printf_'s epilogue), yn_message_ 0x208b1 a 22-row SKIP (register for one temporary).
   draw_bk_image_/draw_bk_image_ptr_ load EDI with an inline `mov edi,eax` pragma before calling the
   compiled tile. The module's CONST does not sit in place (399 of 603 bytes agree: strings of the
   davilex-diff functions between). Gates **290** = baseline, 0 WRONG, DATA **11634** =
   data.baseline; `src/lib/` 161 MATCH, 20 near misses. Next in Q7's group-4 order: dma6.c (53,
   7,672 B).
   2026-12-04: **`src/lib/dma6.c` 47 of 58 MATCH**, with its CONST, _DATA and _BSS identical in place
   (883 bytes; DATA 11634 -> **12517**). The module is 58 functions: rrr_libmap.tsv's 53 plus five
   under its 16-byte floor, named from REKEN's debug info. 11 near misses of 2-16 rows (the IRQ
   handlers, the SB Pro volume functions, InitDMADSP, set_dsp_vars, same_pagep, add_track_fx).
   WCC lays out _BSS by where a symbol is first declared, not by definition order: the module's
   globals of the included fxs.c and irq7.c are defined at those files' starts. Gates **337** =
   baseline, 0 WRONG; `src/lib/` 208 MATCH, 31 near misses. Q7 group 4 is written in full.

0. **Overnight pass of 2026-11-28 (01:06-10:00), QUEUE Q5** (detail in its notes and `src/nearmiss.txt`).
   `player_tick` 0x11eb5 (`src/drive.c`) 136 -> **54 rows**: `want = 0;` first (the game's zero
   register), the vz -> `objects[n].frame` offset split out of the steering `h` into `hz` (both
   GOTCHAS). `player_crash_tick` 0x19497 (`src/tick.c`) stays **114** (28 spellings, best 113).
   Gates: 129 ` MATCH at` = baseline, 0 WRONG, DATA 9677/9677; all of Q5's walked once, none MATCH.
   2026-12-04: two content fixes off the game's bytes, both committed: player_tick 0x11eb5's bounce
   explosion is `rand() % 100 >= 10`/`>= 20` (the game's shared tail `cmp; jl skip; call` at
   0x12625-0x12631 plays when the roll is NOT under the limit; src/ had it inverted, the port was
   right) 54 -> 53 rows, and player_crash_tick 0x19497's `z > 0x80000` test zeroes
   `objects[n].frame` (+0xa at 0x19bcc), not `.anim` 114 -> 113. Gates 338 = baseline, 0 WRONG,
   DATA 12517. A scan for same-mnemonic different-operand rows over all twelve near misses found no
   further field/constant errors; the retired spellings re-tested on the new texts all still lose.

0. QUEUE Q4: a WLINK 10.6 link reproduces RRR.EXE byte for byte (`reverse-engineering/tools/
   link/link.sh`, `LINK: 419179 of 419179`), and since 2026-11-25 **104 library modules link as
   themselves** in place of their blob ranges (`$(cat .work/link/libobjs.args4)` plus
   `--obj .../clib3r_inirt386.OBJ@32d22 --dseg XI@6c668 --dseg YI@6c6a4-12 --dseg DATA32@6c6b8`;
   74 clib + 10 math387 + 20 Fastgraph ASM; dead Fastgraph EXTDEFs resolved through DATA.ASM anchored at
   0x60a56). **The data-object segment order is settled** (discoveries "the data object's segment
   order", `tools/link/dataobj.py`): one merged run per segment name in the order WLINK first heard the names, CONST,
   CONST2, _DATA, XIB, XI, XIE, YIB, YI, YIE, DATA32, _BSS, STACK, runs 4-byte aligned, and inside a
   run the modules in feed order = code-object order (23 content-pinned segments, 0 out of order);
   XIB/XIE/YIB/YIE are WLINK's own bounds-of-XI/YI symbols, which is what blocked inirt386. blob.py
   now places a real object's data segment too (`--obj F.OBJ@code,NAME=data`: the data blob is cut
   into one object per gap, FILES order = merge order, pieces fed as late as their run allows, and
   the XI/YI blocks after inirt386 so WLINK invents XIB/XIE/YIB/YIE around the run) and the link is
   still `LINK: 419179 of 419179`. Since 2026-11-26 **143 real objects link as themselves,
   39 of them with data, BSS or XI/YI entries** (`$(cat .work/link/libobjs.args6)`, `LINK: 419179
   of 419179`). `tools/link/dataplace.py` places their data segments from their own fixups,
   `_BSS` included (STACK comes out at 25,000 bytes). blob.py feeds a gap's head right after the
   placed segment (empty dword-aligned segments pad the run), and pieces whose feed windows overlap
   share one object (discoveries "real data segments link byte-identically"). Left out: nomem (not in
   the game, LIKELY), 386inite, and _matherr/fpeinth on code page 0x3d000. **Four src/ modules
   (ORDER, SHADE, RACEANIM, HUD) link as themselves too, and GUARD and HISCORE after the hiscore.c
   split, RRRIO (out of rrr.c) and MAIN (0x10010-0x11526, src/main.c): 151 real objects**, `$(cat .work/link/libobjs.args11)`,
   `LINK: 419179 of 419179`. More src/ modules can join as their
   whole module matches. Code pages 0x29000/0x3d000 stay blobs (the
   original feed order there is not placement order, QUEUE Q4 note).
   QUEUE Q3 (data comparison) is READY FOR REVIEW: `src/check.sh`'s last line `DATA: 1946 of 5861
   data-segment bytes identical in place` = `src/data.baseline`; mutation: one character of order.c's
   rc_error string -> 1834. Next is Q4 (first WLINK). Smacker hunt (2026-11-25): RRR's Smacker is
   2.1e-2.1j, its decompressor identical to the 2.1g SMACKW32.DLL; no DOS SDK found (discoveries).
   QUEUE Q2 (library map) is READY FOR REVIEW too. The library
   range 0x1B916-0x4142F is mapped in `reverse-engineering/analysis/rrr_libmap.tsv` (tools/libmap.py,
   from REKEN's decoded debug block, tools/wdbg.py + tools/modmatch.py): Smacker 28.8 KB, clib
   26.3 KB, Fastgraph 24.1 KB, SOUNDLIB 16.9 KB, Davilex functions that differ from REKEN's copy
   15.0 KB, emu387 12.9 KB, WINLIB 12.3 KB, unknown 8.4 KB (discoveries "Executables"). Check: the
   TSV is contiguous and sums to 154,394; mutation: a narrower `SMACKER_C` in libmap.py makes it stop.
1. QUEUE.md's first open item. Q1's newest step is a shared index holder in `src/shadeobj2.c`:
   `dropped2_tick` 0x178f6's first damage block reads its stats index through the `int h` the aim
   block uses (`h = bodies[2].stats; stats[h].damage -= 10;`). That makes Watcom emit the `*3 << 4`
   chain once, so the racer-4 block ends in `jmp <chain>` like the game's, the function is exactly
   619 bytes, and the epilogue at 0x17b59 that five callbacks jmp to lands right: `src/check.sh |
   grep -c ' MATCH at'` = 124 of 147 (84.4%), with `dropped0_tick` 0x17b61, `dropped4_tick` 0x17c74,
   `mine_tick`, `sign_tick`, `bomb_tick`, `smoke_tick` and `cactus_tick` MATCHing. The mutations that
   make it fail: `stats[bodies[2].stats].damage -= 10;` back in that block (dropped2_tick to 16 rows,
   the other seven differ again), or a separate `int s` instead of `h` (44 rows). `dropped2_tick`
   itself is a 2-row near miss at the exact length now - one register tie in its last x store, open
   question 32; 2026-11-28 overnight: 16 more vbatch spellings (.work/pi/d2/v.py, v2.py) all cost
   rows, so it stays 2 and `src/check.sh` stays at 128 MATCH, 0 WRONG, DATA 9677/9677; QUEUE Q6's
   next functions are `muis_crash_tick` 0x1a42a (6) and `left_of` 0x1401d (8) - `hit_test` 0x1430e
   holds at 5 (its `h`/`x1` stack slots; 7 more spellings on 2026-11-28, none below 5). 2026-11-29
   overnight: `muis_crash_tick` 0x1a42a stays 6 and `left_of` 0x1401d stays 8 after 28 and 21
   spellings scored serially (.work/pi/mct2/, .work/pi/left_of/); each is now pinned down to ONE
   register pair plus the length the pair decides - muis_crash_tick's `mov eax,[@]` at 0x1a922 is
   the 5-byte moffs form where the game's `mov edx,[@]` needs 6, which is its 6th row (discoveries
   "Toolchain: register parameters and the 5-byte `mov eax,[disp32]`"); `src/check.sh` is still 128
   MATCH of 147 (87.1%), 0 WRONG, DATA 9677/9677. 2026-11-29 overnight, two more:
   `spawn_dropped_object` 0x18759 holds 8 (floor 7, switch arm order `case 2 / default / case 0`; its
   rows are one register mirror that the dispatch construct BELOW the period store decides - open
   question 36) and `follower_tick` 0x167aa holds 9 after 20 more spellings (the `frame = 32` store is
   already byte-identical; a named `int m = n;` costs 15). Both nearmiss lines now start `ON:`; counts
   unchanged at 128 of 147. 2026-11-28 overnight: `ground_check` 0x1889d is a **MATCH**: writing
   `cy = (bodies[n].y >> 16) / 40;` again before the last cell lookup kills WCC's CSE of `cy * map_w`, so the
   quotient survives the branch and each lookup multiplies it into its own register - the game's 584 bytes
   (GOTCHAS "Levers", open question 29 closed). 129 of 147 (87.8%), 0 WRONG, DATA 9677/9677, 16 near misses;
   the whole `src/map.c` 0x18886-0x1918c now MATCHes (the Q4 lead). Q6 round 1 walked `camera_follow` 0x138ed (19, the game's tx spill to [esp+8]) and `muis_tick` 0x130f8 (24, its tail movsx is the byte gap) on 2026-11-28; every Q6 line now carries `ON:` - the last two were `draw_view` 0x11526 (51: a local for `ww - ox` or for the clamp sums costs 80-235, so its slot stores are WCC's own spills) and `ai_waypoint_action` 0x1af83 (64: the extra read is `rrrio.world` 0x751a4, re-materialised by WCC). Eleven Q6 lines carry `ON2:` now - `follower_tick` 0x167aa (9), `bull_crash_tick` 0x19c8c (42), `draw_view` 0x11526 (51), and 2026-11-28 round 2 on `camera_ease_to` 0x13a78 (15: local types 17, `register` inert, a tx intermediate 45, splitting the view-size loads 35-61) and `camera_follow` 0x138ed (19: `volatile short tx` 64 and an address-taken tx 59 rule out its [esp+8] home as a source shape - WCC spilled an ordinary auto; every statement split costs, open question 36) - on top of `left_of` 0x1401d: 8 rows, an aux clobber list on the function itself is inert and no copy or mixed-assignment form moves its ESI/EAX mirror; `spawn_dropped_object`: floor 7, `k = kind` and no `break` in default hold 7 and the if/switch hybrids pay the mirror in the arms they route through), plus `dropped2_tick`, plus round 2 on 2026-11-28 of `hit_test` 0x1430e (5 rows - `register` on a local or a parameter is inert, same bytes and same slots, and declaring `h` last drops its slot into the temporary band) and `muis_crash_tick` 0x1a42a (6 rows - a `#pragma aux` clobber list does move that function's allocation, 12-158 rows, but never the finished4 arm's EAX/EDX); muis_tick 24 took its round 2 on 2026-11-28 (the reversed y difference `(z >> 16) - (y >> 16)` ties at 24 rows and does not buy the tail `movsx edx,dx`, a `-=` temp costs 89-111); Q6's next work is round 2 on its two remaining `ON:` lines (bull_tick 48, ai_waypoint_action 64). Earlier in
   `src/init.c`: `init_objects` 0x148db (1635 B) in front of
   `find_waypoints` 0x1517a lands the game's three jump-table pad bytes at 0x1556c, and
   `find_waypoints` with `unsigned short w` and no n local is 190 -> 0 rows (open question 30).
2. Otherwise: a near miss (item 3). Nothing in 0x10010-0x1B915 is unwritten C any more:
   `blit_sprite` 0x11bb4 and `blit_sprite_trans` 0x17d94 carry `ASM:` lines in `src/nearmiss.txt`
   (the game's two `enter`-frame assembly modules, discoveries "Executables"), so `PROGRESS.md` reads
   129 of 147 (87.8%), 16 near misses, 0 not written, 2 assembly, and `grep -c 'not in src/ yet'
   PROGRESS.md` is 0. What follows is how that C got written: 2026-11-27 wrote the three normal
   ticks, player_tick 0x11eb5 (193 rows),
   bull_tick 0x12826 (208) and muis_tick 0x130f8 (87), into a second new module `src/drive.c`: the
   game lays those three back to back and the three crash ticks back to back with other modules in
   between, and the split is worth 7 rows on player_tick and 4 on muis_tick, because it removes the
   tail merge between the two groups. muis_tick is
   muis_crash_tick's AI plus the damage/fuel test that sets crash4, play_fx(7, distance to RedCat)
   and an anim offset chosen by vz; the two levers that took 112 -> 91 are the separate `if`s for
   damage and fuel (the second `jl` then jumps back into the first crash store) and writing the vz
   thresholds as negative ints (`0xfffb0000` as an int is a huge positive, so WCC compares unsigned;
   -0x50000 gives the game's `jge`); the vz table writes `objects[n].frame` (+0xa), not `anim` (+8).
   bull_tick's 208 is register allocation, not a missing statement: the byte shift between the two
   grows 13 -> 29 -> 114 across the function, the game re-deriving the bodies[] index where we keep
   it in a register. Earlier the same day: the three crash ticks, muis_crash_tick
   0x1a42a (70 rows), bull_crash_tick 0x19c8c (185) and player_crash_tick 0x19497 (282); the three
   crash ticks are per-racer C, not copies - under half their
   instruction streams agree, and only bull's has the racer_contact/racer_bounce block.
   player_crash_tick is the one that reads the keyboard: it names the player's input flags
   key_forward/key_back 0x55fd0/0x55fd4 and the 3x3 steering matrix steer_tbl 0x56030, and writing
   it collapsed the phantom fn_1963e (0x1963e is a basic block inside it), so PROGRESS.md now reads
   146 functions, 80.1%. `stats[].f24`
   is unsigned (the game's tests on it are `test` + `jbe`/`ja`), which is worth four rows on its own,
   and `if (f <= 0) {...} else if (f == 3) {...}` lands the game's block order where
   `if (f > 0) { if (f == 3) ... } else {...}` puts the same bodies the other way round (78 -> 70).
3. Near misses: `src/nearmiss.txt`, first line with an empty status. 2026-11-25: one word takes
   25 rows off `bull_crash_tick` 0x19c8c - the `go == 0` arm's f24 guard is `if (f <= 0)`, not
   `if (f == 0)`, because the game's test is unsigned (`test` + `ja`, discoveries "Toolchain:
   narrow types"), and it is worth 3 more on `muis_crash_tick` 0x1a42a (70 -> 67, now SKIPped:
   36 spellings of the f24/want chains leave one block-placement decision, 22 rows, untouched).
   Splitting `src/tick.c` into one file per crash tick (they share no epilogue in the game, open
   question 27) took `player_crash_tick` 282 -> 276. Same day, in the tick group: the game's
   arithmetic truth test `if (h - stats[bodies[n].stats].heading && h != -1)` (it computes the
   difference and tests it, discoveries "Toolchain: narrow types") is worth 35 rows on `bull_tick`
   0x12826 (208 -> 172) and 5 on `bull_crash_tick`, where the identical two words cost 5 rows on
   `muis_crash_tick` and 72 on `muis_tick` (86) - four near-copies of one routine, four winners, so
   per function only `src/check.sh` decides. Over the six tick and crash-tick functions that is
   1025 -> 947 instruction rows today; `PROGRESS.md`'s counts are unchanged (124 of 147) because
   none of them reached MATCH. **The compiler-version
   explanation is dead** (2026-11-27): the game does link 10.6, but 10.5 and 10.6 produce identical
   segments for all 16 modules, so `src/check.sh` reads 117 MATCH and the same 28 near misses with
   both - the one-register-choice family (open questions 25, 26, 28, 29, 31) is still a C question.
   Two places to spend the next cycles, by prize rather than by row count: `dropped2_tick` 0x178f6
   (mine/sign/bomb/smoke_tick/cactus_tick are already at 0 rows and only wait for its epilogue to land
   at 0x17b59, so score the epilogue address, not the rows: the `s = bodies[X].stats;` holder spelling
   reaches the game's load-EAX shape at 9 rows but 580 of 619 bytes, and the missing ~49 bytes of a
   619-byte function are small enough to read off the disassembly), and the six tick functions
   (70 + 87 + 185 + 193 + 208 + 282 rows, more than every other near miss combined) are first-pass C
   with zero probe cycles spent: the levers that worked on 2026-11-27 (unsigned fields, `if (f <= 0)
   A else if (f == 3) B` block order, one module per function group) have not been swept there. The
   A new instrument sorts that work: `tools/wc/nmclass.py` splits every near miss's rows into register
   `home` rows (the C is right, Watcom picked other registers/slots) and `shape` / one-sided rows (an
   instruction the game has and we lack, or the reverse). It says the small SKIPped misses really are
   homes (ground_check 15 = 2 homes + 3 shape; dropped2_tick 16 = 1 home + 0 shape + 6/9 one-sided),
   while the six ticks are full of one-sided code: muis_crash_tick 22 only-ours (58 B) against 22
   only-game (27 B), bull_crash_tick 53 homes but 49/47 one-sided, player_crash_tick 85 homes with
   74/83 one-sided, player_tick 71 homes with 34/44, bull_tick 58 homes with 66/65, muis_tick 26 homes
   with 22/24. So the ticks are where statements and expression shapes are still wrong, and they are
   the only near misses with real C left in them. cell_effect 0x18b8d matched on 2026-11-23, and so did racer_contact 0x1404a and
   racer_bounce 0x14534 once the four functions 0x1404a-0x1467b moved to `src/racer.c` (MATCHING.md:
   epilogue sharing is per object, and the game shares one only 6 times in the C range - open
   question 27 lists the six, which name the function groups that must share a module). The first
   near miss with an empty status is now `145 0x1af83 ai_waypoint_action` (`71 0x1430e hit_test`
   went to SKIP on 2026-11-24: 71 -> 5, 550 = 550 bytes - only the h/x1 stack slot numbers remain;
   the sin_tbl[h] second product, (h + 0x28) & 0x1f, test 5's y-check as `bodies[b].y > yl` and the
   racer.o declaration tail y1, x2, y2, x3, y3, x4, x1, y4 are the C - see the differs note in
   src/racer.c; `62 0x138ed camera_follow` went to
   SKIP on 2026-11-26: 62 -> 19 with the C established - short vw/vh/tx/ty, int x/y with (short)
   casts, int vx/vy locals, ternaries inline - and what is left is two Watcom allocation ties, one
   declaration family spills tx like the game but mirrors vx/vy, the other does the reverse;
   `15 0x1889d ground_check`, 41 -> 15 on 2026-11-24, inline
   cell indices instead of `ox`/`oy` locals, is open question 29, and `51 0x11526 draw_view` went to
   SKIP on 2026-11-25: register homes only, 190 in-place spellings moved nothing); follower_tick 0x167aa went to
   SKIP at 9. dropped2_tick 0x178f6 went to SKIP on 2026-11-23: the
   mechanism is pinned
   (a second same-shape `stats[...].damage -=` statement flips the first one's load register; see
   the note in src/shadeobj2.c and the probes in .work/probe/S.C) but no block-2 spelling keeps
   block 1 natural *and* the game's RMW tail; it gates mine/sign/bomb/cactus/smoke_tick (0 rows)
   and dropped0/dropped4_tick. 2026-11-27, muis_crash_tick 0x1a42a is written in `src/tick.c`
   (1878 of 1877 bytes, 78 rows); it is not a copy of the other two crash ticks, under half their
   instruction streams agree, and it names racer 4's tick state 0x56018-0x5602c and the puff counter
   0x71ddc. PROGRESS.md reads 147 functions, 117 identical (79.6%), 23 near misses, and 7 not
   written: blit_sprite 0x11bb4 and blit_sprite_trans 0x17d94 are assembly (the only two `enter`
   frames in the C range) so they are not C matches to chase, and 5 C functions remain, smallest
   first:
   bull_crash_tick 0x19c8c (1950 B), muis_tick 0x130f8 (2037 B),
   player_crash_tick 0x19497 (2037 B - `fn_1963e` 0x1963e is a basic block of it, its only "call"
   at 0x18f3e is `mov eax, 0x6fbe8`, so the 423 + 1614 B in PROGRESS.md are one function),
   bull_tick 0x12826 (2258 B), player_tick 0x11eb5 (2417 B). The next MATCH may still come from a
   near miss: the five 0-row dropped/mine/sign/bomb
   lines wait on dropped2_tick. Another is likely from the module boundaries of item 4: a function
   whose epilogue the game keeps for itself must not share a file with the one ours merged into
   (`src/nearmiss.txt`, MATCHING.md).
   2026-11-28: `sound_init` 0x1043a went to MATCH (125) on a Watcom declaration, not a spelling:
   fn_1d2a6 0x1d2a6 is `mov [0x5fe99],eax; ret`, so `#pragma aux fn_1d2a6 parm [edx][ebx][ecx][eax]
   modify exact [eax]` lets easy_init reuse its ECX/EBX/EDX (10 -> 2) and the reversed parm list lands
   the game's argument-materialisation order (2 -> 0). The old rule in open question 26, "WCC
   rematerialises register arguments whatever it knows about the callee", came from probing plain
   `modify`, which only adds to the default clobber set; it is withdrawn and the two levers are in
   `reverse-engineering/watcom-levers.md`. They are worth re-checking against every near miss where the
   game reuses argument registers across a call.
   2026-11-28, two near misses rewritten against their own dataflow; `src/check.sh` was at 124
   MATCH and `PROGRESS.md` reads 124 of 147 (84.4%), 21 near misses, 0 not written, 2 assembly.
   Content, not spelling, is what moves the big ones now: `ai_waypoint_action` 0x1af83 145 -> 64 rows
   because the game has a sixth waypoint action, `f4 == 4` "wait" (both jump tables 0x1af53/0x1af6b
   hold six entries, action 4 is a fallthrough), action 3 is written in both switches but WCC emits
   its body once at 0x1b25e for both: the tables are six entries each, 0x1af53 = 0x1b465, 0x1b465,
   0x1b196, 0x1b157, 0x1b25e, 0x1b2c7 for the `jmp [edx*4+0x1af53]` at 0x1b14f and 0x1af6b = 0x1b465,
   0x1b465, 0x1b389, 0x1b34a, 0x1b25e, 0x1b407 for the `jmp [edx*4+0x1af6b]` at 0x1b342), racer 4's rocket arm reads **script2**'s
   argument not script4's (0x1b3bf `mov edx,[eax+0x57c98]`, a game bug, copied), and the fallback's
   drop kind rides in the argument (`spawn_dropped_object(n, 4)`, -11 rows). `bodies[r].speed` is at
   +0x18, not the +0x1c a research note said: a fixup on a named array hides the displacement from
   every check (GOTCHAS.md, Matching). `player_tick` 0x11eb5 193 -> 189 rows and that is the wall -
   its waypoint-distance `abs()` pair wants its operands mirrored (-4) but 71 rows are register homes
   (game frame 0x10: go [esp], vv [esp+4], m [esp+8], h [esp+0xc], want in EBP; ours 0x14 with h in
   EDI), the `want == 3` body is out of line at 0x120cd, and chained zero stores, both `want`-chain
   spellings and four spellings of the friction test (the game's `imul eax,edi,0x3e8` + `shl eax,0x10`
   against WCC's shift chain for the folded 65536000, the only nmrefs constant difference there) all
   score 193 or worse. `dropped2_tick` 0x178f6 stays at 2 rows.
   2026-11-28: `main` 0x111e8 went to MATCH, `src/check.sh 2>&1 | grep -c ' MATCH at'` = 126 of 147
   (85.7%), 19 near misses listed by check.sh (21 with the two ASM). It was block placement, and the
   lever is a negated test pair: the quit-after-finish fill is `if (!finished2)` with `if
   (!finished4)` inside each arm. Every positive-test spelling of that same behaviour merges the
   game's two `finish_order[1] = 2` stores (794 of 806 bytes, 11-14 rows) and removing any one of the
   three `!` costs a row; 72 spellings in .work/probe/mn, each compiled in place by `tools/wc/inplace.py`
   (0.8 s a compile). Matched with it: the expected module prize is not there - giving init_game
   0x10817, finish_check 0x10eff, start_lights 0x1103e and main their own file (the main.c string
   blocks in `rrr_funcs.tsv`) changes no row count, so start_lights' 3 rows are not an object question
   (open question 27). Tool fix: nmrefs filtered unnamed 0x40000-0x60000 addresses off the game's side
   only, so every MATCHed function that prints a string read `DIFFER`; both sides are filtered now and
   `nmrefs main` says refs 75/75 same with no one-sided jump-target block (GOTCHAS, Matching).
   2026-11-25: `ai_waypoint_action` 0x1af83 stays at 64 rows, 1151 of 1254 B, with its if/else-if
   dispatch. A probe whose racer test is `switch (racer)` gets the game's two missing behaviours (the
   script index homed in a register so the arms re-derive the offset, and two wait bodies) at 39 rows,
   but WCC's switch tree is not the game's two cmp/jne - no spelling of the chain gives the index a
   home. See the differs note in `src/ai.c` and nearmiss.txt.
   2026-11-28: `src/check.sh` is at 129 MATCH (129/147, 87.8%); `src/data.baseline` 9677/9677.
   QUEUE: Q2 (library map) and Q4 (first WLINK) are both marked READY FOR REVIEW - Q4's Accept line
   holds, `link.sh .work/link/q4check $(cat .work/link/libobjs.args11)` -> `LINK: 419179 of 419179
   file bytes identical`, every section IDENTICAL, 9909/9909 fixups identical. `muis_crash_tick`
   0x1a42a is a known hard near-miss (SKIP, 6 rows = 5 home + 1 ret): the else-arm register lever is
   the fixmul **if-arm's IR length** (probe .work/probe/mcd/), confirmed empirically - deleting the
   sin fixmul flips the else arm to the game's allocation (n->EAX), a shared speed temp does not,
   a shared heading temp gives a third pattern (n->EBX). Yet the game's if-arm has BOTH fixmuls with
   byte-identical bytes to our plain form, so it behaves like a short if-arm in the allocator with
   no plain C form found (a paradox). MIRROR: bull_crash_tick's finished2 arm (the same 4-statement
   C) emits n->EAX/ptr->EDX in OUR build - the game's muis pattern - while the game's bull arm emits
   n->EDX/5n->EAX; each function's surrounding structure fixes the other's allocation, so the arm C
   cannot be copied to fix it. A 1-byte length gap (ours 1876 B, game 1877) misaligns the ret. The
   tractable Q5 targets now: muis_tick 0x130f8 (24 rows, 14 home), bull_crash_tick 0x19c8c (42),
   bull_tick 0x12826 (48 after 2026-11-28, `ON:`), ai_waypoint_action 0x1af83 (64), player_crash_tick 0x19497 (114),
   player_tick 0x11eb5 (136); `bull_crash_tick` is `ON:` after 2026-11-28's 32 spellings (floor 42).
4. Later: the rest of the module boundaries in 0x10010-0x1B915 (one source file per original
   module; `src/racer.c` 0x1404a-0x1467b found from epilogue sharing and `src/init.c`
   0x148db-0x1585d from its string block head ('player_direction : %d wp: %d' 0x50e04 runs into
   'init.c' 0x50e22), the shared epilogue and now the jump-table pad - open question
   27 lists the six shares the game has, each pair surely in one module); Davilex's
   libraries (REKEN's debug info names their modules); REKEN, RRRMENU, INTRO.
