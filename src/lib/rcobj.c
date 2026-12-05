/* rcobj.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\rcobj.c): the object slots, their sprite
   slots and the animation set. Four `winlib` rows in rrr_libmap.tsv, 0x25a11-0x25c55 in RRR.EXE, the
   same bytes as REKEN's copy; names from REKEN's debug info (register calls are written there with
   WCC's trailing `_`; the upper-case ones are __pascal, cf. ALIGN_OBJECT's `ret 4` at 0x25a9a).
   All four are written: ALIGN_OBJECT 0x25a11-0x25a9d, init_animations 0x25a9d-0x25b5d,
   alloc_animations 0x25b5d-0x25bbd and alloc_objects 0x25bbd-0x25c55. Not in this file at all:
   0x25c55-0x2631f, the row rrr_libmap.tsv calls `davilex-diff` (evidence: strings) - REKEN names four
   more rcobj.c functions (DO_OBJECT_ANIM_CYCLE_, INIT_OBJECTS_, set_object_anim_, hide_object_),
   whose RRR copies are not byte-for-byte REKEN's. 2026-12-05: Kleurboek's RKLEUR.EXE has all four
   byte for byte (research/discoveries.md "Sibling Davilex titles"); DO_OBJECT_ANIM_CYCLE 0x25c55,
   INIT_OBJECTS 0x2602b, set_object_anim 0x260b7 and hide_object 0x261a9 are below, so the module
   is complete. */

#include <stdlib.h>

/* The three record types, sized by the code here: 16-byte object and sprite slots (0x25a3e/0x25a4d
   `shl edx,4`), 8-byte animation records (0x25aca `shl eax,3`, 0x25b1c `[esi+edx*8]`). Field names
   and uses are src/rrr.h's (`struct object`, `struct sprite`, `struct animset`), which the game's own
   C already matched byte for byte; only what these two functions touch is fixed by the bytes:
   object +2 (a sprite slot index), +4 and +6 (the pair ALIGN_OBJECT copies), sprite +0, +2 (written),
   +8 (read), and the animation record's two words and one dword. */
typedef struct {
    short period;           /* +0 */
    short sprite;           /* +2 */
    short x, y;             /* +4, +6 */
    short anim, frame;      /* +8, +0xa */
    void (*callback)(int);  /* +0xc called with the object number (0x25d21 `mov eax,esi`) */
} object;
typedef struct {
    short  x;               /* +0 */
    short  y;               /* +2 */
    unsigned char *img;     /* +4 */
    short  mode;            /* +8 */
    short  w, h, fe;        /* +0xa, +0xc, +0xe */
} sprite;
typedef struct {
    short  f0;              /* +0 */
    short  image;           /* +2 an xvga_mem_images index (set_object_anim/hide_object check it) */
} animstep;
typedef struct {
    short  count;           /* +0 the highest frame number */
    short  f2;              /* +2 */
    animstep *steps;        /* +4 */
} animset;
typedef struct {            /* rcimgret.c's 12-byte record */
    void  *img;             /* +0 */
    short  w, h;            /* +4, +6 */
    short  f8, fa;          /* +8, +0xa */
} memimage;

/* REKEN's names for this module's globals (wdbg.py REKEN.EXE globals: `_object_cycle`,
   `_max_object_ptr`, `_max_anim_ptr`, `_init_animation_ok`, `_alloc_object_ok`, `_xvga_objects`,
   `_xvga_anims`). STRONGLY SUPPORTED for the five used here: RRR's rcobj.c code touches a word at
   0x600c8 (ALIGN_OBJECT's bound), a word at 0x600ca (the animation count init_animations stores), a
   word at 0x600cc (the flag it sets to 1), a pointer at 0x804b8 (the object slots, adjacent to the
   animation pointer at 0x804bc - REKEN's `_xvga_objects`/`_xvga_anims` are adjacent too), and
   `sprites` 0x5fec0 is not one of REKEN's rcobj.c globals, so it keeps the name rrr_names.txt gives
   it. src/rrr.h calls 0x600c8 num_objects and 0x804bc animset. */
extern object  *xvga_objects;       /* 0x804b8 */
extern sprite  *sprites;            /* 0x5fec0 */
extern short    num_objects;        /* 0x600c8, REKEN's max_object_ptr */
extern short    max_anim_ptr;       /* 0x600ca */
extern short    init_animation_ok;  /* 0x600cc */
extern animset *xvga_anims;         /* 0x804bc */
extern short    alloc_object_ok;    /* 0x600ce, REKEN's alloc_object_ok: the word alloc_objects
                                       sets to 1 last (0x25c44); REKEN's rcobj.c data run puts it
                                       right after init_animation_ok 0x600cc, same size (STRONGLY
                                       SUPPORTED, cf. the names-file aliases) */

extern long     object_cycle;       /* 0x600c4, REKEN's rcobj.c _object_cycle: DO_OBJECT_ANIM_CYCLE's
                                       tick counter (0x25cde `inc dword`), the dword before
                                       max_object_ptr as in REKEN's data run */
extern char     xvga_sprites_alloc; /* 0x5febc, rctools.c */
extern short    alloc_mem_images_ok;   /* 0x600da, rcimgret.c */
extern memimage *xvga_mem_images;   /* 0x600d0, rcimgret.c */
extern short    max_mem_image_ptr;  /* 0x600d4, rcimgret.c */
extern short    max_sprite_ptr;     /* 0x7f964, rctools.c */

extern void rc_error(char *fmt, ...);       /* 0x1be78, WINLIB rctools.c */
short alloc_animations(short count);        /* 0x25b5d, this module */

/* Copy an object's position into its sprite slot, rounding x down to a 4-byte boundary unless the
   slot's mode is 1 (0x25a52 `cmp word [ebx+8],1`), which is what the `sar/shl/sbb/sar/shl` at
   0x25a63-0x25a70 are: C's `/ 4 * 4` with its truncation toward zero. The bound test is `>=`
   (0x25a15 `cmp cx, word [0x600c8]; jl` past the error) and the parameter, at entry [esp+4] for the
   `ret 4`, is a `short` (compared as CX). Each of the three uses re-derives objects[] and sprites[]
   from the globals - 0x25a39/0x25a79 both `mov eax/[edx], 0x804b8` - so no local pointer is allowed.
   The line number 32 is the game's, 0x25a22 `push 0x20`. */
void __pascal ALIGN_OBJECT(short obj)
{
    if (obj >= num_objects)
        rc_error("%s(%d) : align object : object %d is out of array bounds", "rcobj.c", 32, obj);
    if (sprites[xvga_objects[obj].sprite].mode == 1)
        sprites[xvga_objects[obj].sprite].x = xvga_objects[obj].x;
    else
        sprites[xvga_objects[obj].sprite].x = xvga_objects[obj].x / 4 * 4;
    sprites[xvga_objects[obj].sprite].y = xvga_objects[obj].y;
}

/* EAX = the caller's -1-terminated animation table. Count it (a `short` index: 0x25b43 `cmp bx,
   word [0x600ca]`, 0x25ac7 `movsx eax,bx`), with a safety fuse so a table without its terminator
   cannot spin forever (0x25aaa `inc edx; cmp dx,0x2710`), tell alloc_animations how many there are,
   and on its failure return the game's 2000 (0x25b05 `mov eax,0x7d0`) instead of 0. The terminator is
   two separate word tests, +2 first and +0 second (0x25acf/0x25ad8 `movsx`, `cmp -1`, `je`/`jne`).
   The copy loop re-reads xvga_anims from the global before every store (0x25b16/0x25b24/0x25b34) and
   reuses the same index register EDX, scaled by 8. The 8-byte records are read through the parameter
   in ESI, which is never re-derived. Line numbers 56 and 65 are the game's, 0x25ab2 `push 0x38` and
   0x25af4 `push 0x41`. */
short init_animations(animset *list)
{
    short i;
    short fuse;

    fuse = 0;
    for (i = 0; list[i].f2 != -1 && list[i].count != -1; i++) {
        fuse++;
        if (fuse > 10000)
            rc_error("%s(%d) : internal safety fuse blown (init_animations)", "rcobj.c", 56);
    }
    max_anim_ptr = i;
    if (alloc_animations(i)) {
        rc_error("%s(%d) : out of memory alloc animations", "rcobj.c", 65);
        return 2000;
    }
    for (i = 0; i < max_anim_ptr; i++) {
        xvga_anims[i].count = list[i].count;
        xvga_anims[i].f2 = list[i].f2;
        xvga_anims[i].steps = list[i].steps;
    }
    init_animation_ok = 1;
    return 0;
}

/* EAX = the number of animation records. Unlike init_animations, which calls this with the length it
   counted, the game takes its own argument: the count is kept in ECX (0x25b60 `mov ecx,eax`) and the
   loop bound is that register (0x25bb2 `cmp ax,cx`), not the global 0x600ca it stores first (0x25b62
   `mov word [0x600ca],ax`). malloc's size is `count * 8` - 0x25b68 `cwde` then `shl eax,3`, so the
   parameter is a `short` - and its result is stored in xvga_anims 0x804bc before being tested
   (0x25b71/0x25b76). Out of memory returns the game's 2000 (0x25b7a `mov eax,0x7d0`) with no message
   at all. The zeroing loop's counter is 16-bit (0x25b8d `movsx edx,ax`) and re-reads xvga_anims from
   the global for every store (0x25b87/0x25b98/0x25ba5); it clears +4 (the dword steps) first, then
   +2, then +0. */
short alloc_animations(short count)
{
    short i;

    max_anim_ptr = count;
    xvga_anims = malloc(count * 8);
    if (!xvga_anims)
        return 2000;
    for (i = 0; i < count; i++) {
        xvga_anims[i].steps = 0;
        xvga_anims[i].f2 = 0;
        xvga_anims[i].count = 0;
    }
    return 0;
}

/* EAX = the number of object slots. Same shape as alloc_animations - count into ECX (0x25bc0) and
   used as the loop bound (0x25c3f `cmp dx,cx`), `cwde`/`shl eax,4` for count * 16, malloc's result
   stored in xvga_objects 0x804b8 (0x25bd1) before the test - but here the failure path reports
   (0x25bda-0x25beb: the game's line number 110, `push 0x6e`, then the two literals) and the return
   value is held in a local through both arms and copied to EAX once at the shared exit
   (0x25c4f `mov eax,ebx`): 2000 in EBX before rc_error runs (0x25be6, legal because rc_error's
   varargs are pushed and EBX survives the call), 0 after the loop (0x25c4d `xor ebx,ebx`).
   alloc_object_ok is set after the loop, so it is inside the success arm (0x25c44). The init loop
   writes +2 = the counter itself (0x25c05 `mov word [ebx+eax+2],dx`, the counter's own 16-bit
   register), then +8, +0xa, +0 = 0xffff and +0xc, re-reading the global every store. */
short alloc_objects(short count)
{
    short i;
    short r;

    num_objects = count;
    xvga_objects = malloc(count * 16);
    if (!xvga_objects) {
        rc_error("%s(%d) : out of memory alloc objects", "rcobj.c", 110);
        r = 2000;
    } else {
        for (i = 0; i < count; i++) {
            xvga_objects[i].sprite = i;
            xvga_objects[i].anim = 0;
            xvga_objects[i].frame = 0;
            xvga_objects[i].period = -1;
            xvga_objects[i].callback = 0;
        }
        alloc_object_ok = 1;
        r = 0;
    }
    return r;
}

/* 0x25c55. DO_OBJECT_ANIM_CYCLE (CONFIRMED: RKLEUR's rcobj.c, 982 bytes byte-identical). One
   animation tick: for every object with a positive period whose period divides the tick count, call
   its function, check its animation, frame, sprite slot and image, give the sprite the frame's mode,
   step the frame, and give the sprite the image; then every active object's position goes to its
   sprite. A bad frame is reported and reset to 0 (0x25dbd `xor esi,esi` before the call). Lines
   139-203 are the game's. */
void __pascal DO_OBJECT_ANIM_CYCLE(void)
{
    short i;
    short anim;
    short frame;
    short spr;
    short image;

    if (!init_animation_ok)
        rc_error("%s(%d) : you need to call init animations first!", "rcobj.c", 139);
    if (!alloc_object_ok)
        rc_error("%s(%d) : you need to call alloc_objects first!", "rcobj.c", 142);
    if (!xvga_sprites_alloc)
        rc_error("%s(%d) : you need to call alloc_xvga_sprites first!", "rcobj.c", 145);
    if (!alloc_mem_images_ok)
        rc_error("%s(%d) : you need to allocate mem_images first!", "rcobj.c", 148);
    object_cycle++;
    for (i = 0; i < num_objects; i++) {
        if (xvga_objects[i].period <= 0)
            continue;
        if (object_cycle % xvga_objects[i].period == 0) {
            if (xvga_objects[i].callback)
                xvga_objects[i].callback(i);
            else
                rc_error("%s(%d) : object (%d) : func error (null?) !", "rcobj.c", 162, i);
            anim = xvga_objects[i].anim;
            if (anim < 0 || anim > max_anim_ptr)
                rc_error("%s(%d) : animation %d used, is out side bounds.\nObject nr: %d", "rcobj.c", 166, anim, i);
            frame = xvga_objects[i].frame;
            if (frame < 0 || frame > xvga_anims[anim].count) {
                rc_error("%s(%d) : illegal frame encountered object #%d, anim %d, frame %d.\n", "rcobj.c", 170, i, anim, frame);
                frame = 0;
            }
            spr = xvga_objects[i].sprite;
            if (spr < 0 || spr >= max_sprite_ptr)
                rc_error("%s(%d) : animation %d used, is out side bounds.\nObject nr: %d", "rcobj.c", 176, anim, i);
            image = xvga_anims[anim].steps[frame].image;
            if (image < 0 || image >= max_mem_image_ptr)
                rc_error("%s(%d) : image %d used, is out side bounds (%d).\nObject nr: %d", "rcobj.c", 180, image, max_mem_image_ptr, i);
            sprites[spr].mode = xvga_anims[anim].steps[frame].f0;
            switch ((unsigned short)xvga_anims[anim].steps[frame].f0) {
            case 1: case 2: case 4: case 5: case 6:
                break;
            default:
                rc_error("%s(%d) : unknown animation sprite type : anim %d, frame %d.\nsprite nr: %d, sort =%d", "rcobj.c", 192, anim, frame, spr, xvga_anims[anim].steps[frame].f0);
            }
            if (xvga_anims[anim].count > 0)
                xvga_objects[i].frame = (frame + 1) % xvga_anims[anim].count;
            else
                rc_error("%s(%d) : animation %d has a_max_frames set to %d, Object %d", "rcobj.c", 199, anim, xvga_anims[anim].count, i);
            if (xvga_mem_images[image].img == 0)
                rc_error("%s(%d) : trying to dereference a NULL pointer object %d, image = %d, anim = %d , frame = %d.", "rcobj.c", 203, i, image, anim, frame);
            sprites[spr].img = xvga_mem_images[image].img;
            sprites[spr].w = xvga_mem_images[image].w;
            sprites[spr].h = xvga_mem_images[image].h;
        }
        sprites[xvga_objects[i].sprite].x = xvga_objects[i].x;
        sprites[xvga_objects[i].sprite].y = xvga_objects[i].y;
    }
}

/* 0x2602b. INIT_OBJECTS (CONFIRMED: RKLEUR's rcobj.c, 140 bytes byte-identical). __pascal (`ret 4`):
   copy the caller's object table into the slots, field by field. Line 227 is the game's (`push 0xe3`). */
void __pascal INIT_OBJECTS(object *list)
{
    short i;

    if (!alloc_object_ok)
        rc_error("%s(%d) : you need to call alloc_objects first!", "rcobj.c", 227);
    for (i = 0; i < num_objects; i++) {
        xvga_objects[i].x = list[i].x;
        xvga_objects[i].y = list[i].y;
        xvga_objects[i].sprite = list[i].sprite;
        xvga_objects[i].period = list[i].period;
        xvga_objects[i].callback = list[i].callback;
    }
}

/* 0x260b7. set_object_anim (CONFIRMED: RKLEUR's rcobj.c, 242 bytes byte-identical). Check the
   animation, the frame, the frame's image and the object, then set the object's animation and frame.
   Lines 246, 249, 253, 256 are the game's. */
void set_object_anim(int obj, int anim, int frame)
{
    int image;

    if (anim < 0 || anim > max_anim_ptr)
        rc_error("%s(%d) : illegal frame encountered object #%d, anim %d, frame %d.\n", "rcobj.c", 246, obj, anim, frame);
    if (frame < 0 || frame > xvga_anims[anim].count)
        rc_error("%s(%d) : animation %d used, is out side bounds.\nObject nr: %d", "rcobj.c", 249, anim, obj);
    image = xvga_anims[anim].steps[frame].image;
    if (image < 0 || image >= max_mem_image_ptr)
        rc_error("%s(%d) : image %d used, is out side bounds (%d).\nObject nr: %d", "rcobj.c", 253, image, max_mem_image_ptr, obj);
    if (obj < 0 || obj > num_objects)
        rc_error("%s(%d) : object #%d used, is out side bounds (max = %d).\n", "rcobj.c", 256, obj, num_objects);
    xvga_objects[obj].anim = anim;
    xvga_objects[obj].frame = frame;
}

/* 0x261a9. hide_object (CONFIRMED: RKLEUR's rcobj.c, 374 bytes byte-identical). The same checks for
   the object's current animation, frame, image and sprite slot, then move the sprite and the object
   to minus the image's size: off the top left of the screen. Lines 272-288 are the game's. */
void hide_object(int obj)
{
    int anim;
    int frame;
    int image;
    int spr;

    if (obj < 0 || obj > num_objects)
        rc_error("%s(%d) : object #%d used, is out side bounds (max = %d).\n", "rcobj.c", 272, obj, num_objects);
    anim = xvga_objects[obj].anim;
    if (anim < 0 || anim > max_anim_ptr)
        rc_error("%s(%d) : animation %d used, is out side bounds.\nObject nr: %d", "rcobj.c", 276, anim, obj);
    frame = xvga_objects[obj].frame;
    if (frame < 0 || frame > xvga_anims[anim].count)
        rc_error("%s(%d) : illegal frame encountered object #%d, anim %d, frame %d.\nObject nr: %d", "rcobj.c", 280, obj, anim, frame);
    image = xvga_anims[anim].steps[frame].image;
    if (image < 0 || image >= max_mem_image_ptr)
        rc_error("%s(%d) : image %d used, is out side bounds (%d).\nObject nr: %d", "rcobj.c", 284, image, max_mem_image_ptr, obj);
    spr = xvga_objects[obj].sprite;
    if (spr < 0 || spr >= max_sprite_ptr)
        rc_error("%s(%d) : animation %d used, is out side bounds.\nObject nr: %d", "rcobj.c", 288, anim, obj);
    xvga_objects[obj].x = sprites[spr].x = -xvga_mem_images[image].w;
    xvga_objects[obj].y = sprites[spr].y = -xvga_mem_images[image].h;
}
