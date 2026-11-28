/* beep.c - Davilex WINLIB (C:\PROTMOD\WINLIB\mgl2\fg2\beep.c), PC-speaker tones and a clock() wait.
   0x26af5-0x26c17 in RRR.EXE, the same bytes as REKEN's copy; names from REKEN's debug info.
   The upper-case entries are __pascal: arguments pushed left to right, the callee pops them. */
#include <conio.h>
#include <time.h>

int __pascal CALCNOTEFREQ(short oct, short nt)
{
    short i;
    int note = nt;
    int octave = oct;
    int f = 33;

    if (octave > 5) octave = 5;
    if (octave < 2) octave = 2;
    if (note > 12) note = 12;
    if (note < 0) note = 0;
    for (i = 0; i < octave; i++)
        f += f;
    for (i = 0; i < note; i++)
        f = f * 1059 / 1000;
    return f;
}

void __pascal SPEAKERON(void)
{
    outp(0x61, inp(0x61) | 3);
}

void __pascal SETLATCH(unsigned char v)
{
    outp(0x43, v);
}

void __pascal SPEAKEROFF(void)
{
    outp(0x61, inp(0x61) & ~2);
}

void __pascal PLAYFREQ(int freq)
{
    short d;
    int e;

    if (freq != 0) {
        e = 1190000 / freq;
        SPEAKERON();
        d = e;
        outp(0x42, d % 256);
        outp(0x42, d / 256);
    }
}

void __pascal PLAYNOTE(short octave, short note)
{
    SETLATCH(0xb6);
    PLAYFREQ(CALCNOTEFREQ(octave, note));
}

void __pascal WAITMILLISEC(int ms)
{
    clock_t t;

    t = ms * 100 / 10;
    t += clock() * 100;
    while (clock() * 100 < t)
        ;
}
