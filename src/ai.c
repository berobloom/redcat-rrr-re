/* ai.c - the computer racers' own code (address order, module boundary unknown yet).
 * ai_waypoint_action gets its own object because its switch jump tables sit in the
 * gap before it (0x1af53, 0x1af6b in the game), which objmatch would otherwise read
 * as the tail of ai_script_find (0x1aedf) and score as a diff. */
#include "rrr.h"

/* ---- 0x1af83 ai_waypoint_action ------------------------------------------------------------
 * A computer racer has reached a waypoint. If that waypoint number is in its
 * script, run the scripted action (f4: 1 rocket aimed with aim_at_player, 2
 * drop the kind in f8, 3 boost, 4 wait); otherwise the random fallback
 * (discoveries.md): 10% drop a mine or bomb (kind 0 or 4, half each), else 10%
 * boost. Both script tables are empty in the EXE, so the fallback is all that
 * ever runs. The two racer branches are separate copies of the same switch over
 * script2 and script4, which is why Watcom computes [0x751a4] * 720 + i * 24
 * once and adds the two table bases as displacements.
 * -------------------------------------------------------------------------------------------- */

/* MATCH (2026-12-04, QUEUE Q5). Three pieces of content were missing before (145 -> 64 rows):
 * the switch's sixth arm (f4 = 4, wait; both jump tables at 0x1af53/0x1af6b hold six entries),
 * racer 4's rocket arm reading script2's f8 (0x1b3bf, CONFIRMED by the fixup), and the fallback's
 * two literal spawn_dropped_object calls. The last 64 rows were one effect: the game gives i a
 * home in ECX and re-derives everything at the top of racer 2's rocket arm (0x1b196), so its arms
 * do not share values and its wait bodies do not merge. An unreferenced label at the start of
 * each rocket arm (`rocket2:`, `rocket4:`) gives exactly that: with only racer 2's it is 33 rows,
 * with both 0 (.work/pi/q5/a1-a3.py). CONFIRMED that the labels reproduce the bytes; LIKELY that
 * the original source had labels or goto targets there (their names are unknown - WCC warns
 * W118 for them). Labels between the arm's tests, `goto`s from racer 4's arm into racer 2's,
 * do/while(0) wrappers (33) and a block (64) are not it. Before that, ~110 spellings sat at 64:
 * the racer test as `switch (racer)` (39-73, a range tree the game does not have), i declared
 * register/long/short/split, a world local (188), guard clauses, `int h` for the aim argument,
 * `default: break;` (+4), case 4's else first (+13), case 1 or 3 first (~150).
 */
void ai_waypoint_action(int racer, int n)
{
    int i = ai_script_find(racer, n);

    if (i < 0) {
        if (rand() % 100 < 10) {
            if (rand() % 100 < 50) {
                if (stats[bodies[racer].stats].drops == 0)
                    return;
                if (stats[bodies[racer].stats].damage < 0)
                    return;
                spawn_dropped_object(racer, 0);
                play_fx(20, 0);
                return;
            } else {
                if (stats[bodies[racer].stats].drops == 0)
                    return;
                if (stats[bodies[racer].stats].damage < 0)
                    return;
                spawn_dropped_object(racer, 4);
            }
            play_fx(20, 0);
            return;
        }
        if (rand() % 100 >= 10)
            return;
        if (stats[bodies[racer].stats].boosts == 0)
            return;
        bodies[racer].speed += 8 << 16;
        bodies[racer].vz += 8 << 16;
        play_fx(16, 0);
        stats[bodies[racer].stats].boosts--;
        play_fx(17, 0);
        return;
    }
    if (racer == 2) {
                switch (script2[rrrio.world][i].f4) {
        case 2:
            if (stats[bodies[racer].stats].drops != 0
                && stats[bodies[racer].stats].damage >= 0) {
                spawn_dropped_object(racer, script2[rrrio.world][i].f8);
                play_fx(20, 0);
            }
            break;
        case 1:
        rocket2:
            if (stats[bodies[racer].stats].rockets != 0
                && stats[bodies[racer].stats].damage >= 0) {
                stats[bodies[racer].stats].heading = aim_at_player(racer,
                    stats[bodies[script2[rrrio.world][i].f8].stats].heading);
                fire_rocket(racer);
                play_fx(20, 0);
            }
            break;
        case -1:
        case 0:
            break;
        case 3:
            if (stats[bodies[racer].stats].boosts != 0) {
                bodies[racer].speed += 8 << 16;
                bodies[racer].vz += 8 << 16;
                play_fx(16, 0);
                stats[bodies[racer].stats].boosts--;
                play_fx(17, 0);
            }
            break;
        case 4:
            if (waypoint_index0 - 1 < script2[rrrio.world][i].f14) {
                wait2 = 1;
                bodies[racer].speed = 0;
                stats[bodies[racer].stats].heading = aim_at_player(racer, 0);
            } else {
                wait2 = 0;
            }
            break;
        }
    } else if (racer == 4) {
                switch (script4[rrrio.world][i].f4) {
        case 2:
            if (stats[bodies[racer].stats].drops != 0
                && stats[bodies[racer].stats].damage >= 0) {
                spawn_dropped_object(racer, script4[rrrio.world][i].f8);
                play_fx(20, 0);
            }
            break;
        case 1:
        rocket4:
            if (stats[bodies[racer].stats].rockets != 0
                && stats[bodies[racer].stats].damage >= 0) {
                stats[bodies[racer].stats].heading = aim_at_player(racer,
                    stats[bodies[script2[rrrio.world][i].f8].stats].heading);
                fire_rocket(racer);
                play_fx(20, 0);
            }
            break;
        case -1:
        case 0:
            break;
        case 3:
            if (stats[bodies[racer].stats].boosts != 0) {
                bodies[racer].speed += 8 << 16;
                bodies[racer].vz += 8 << 16;
                play_fx(16, 0);
                stats[bodies[racer].stats].boosts--;
                play_fx(17, 0);
            }
            break;
        case 4:
            if (waypoint_index0 - 1 < script4[rrrio.world][i].f14) {
                wait4 = 1;
                bodies[racer].speed = 0;
                stats[bodies[racer].stats].heading = aim_at_player(racer, 0);
            } else {
                wait4 = 0;
            }
            break;
        }
    }
}
