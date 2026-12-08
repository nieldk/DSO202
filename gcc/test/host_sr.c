/* Host test of srsave.c: writes /tmp/t.sr, checked by test_sr.py */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "Menu.h"
#include "Process.h"

s16 PopMenu1_Value[16];
u8 PopMenu3_Value[8];
const u16 DEPTH[] = { 1024, 2048, 4096, 8192 };
u16 Smpl[0x4000];
u8 DiskBuf[4160];
uc16 PSC[20] = { 2 }, ARR[20] = { 29 };
s16 kg[4] = { 2044, 2046, 2011, 2046 };
s16 *KgA = &kg[0], *KgB = &kg[2];
u8 KindA, KindB, GainA, GainB;
uc8 GK[] = { 1, 2, 5, 10, 20, 1, 2, 4, 10, 20 };
u8 __wrap_Save_Csv(s16);
void smooth_capture(void) {}

static FILE *f;
static u32 tot;
u8 OpenFileWr(u8 *b, u8 *n, u16 *c, u32 *d) { f = fopen("/tmp/t.sr", "wb"); return f ? 0 : 1; }
u8 ProgFileSec(u8 *b, u16 *c) { fwrite(b, 1, 4096, f); tot += 4096; return 0; }
u8 CloseFile(u8 *b, u32 len, u16 *c, u32 *d)
{
    fclose(f);
    truncate("/tmp/t.sr", len);
    return 0;
}
void Make_Filename(s16 n, u8 *s) {}
void PrintClk(u16 a, u16 b, u8 c) {}
#include <unistd.h>

int main(int argc, char **argv)
{
    int i;

    PopMenu1_Value[WIN_Depth] = atoi(argv[1]);
    PopMenu1_Value[TIM_Base] = 0;
    PopMenu1_Value[CH1_Vol] = 6;      /* 1 V/div */
    PopMenu1_Value[CH2_Vol] = 3;      /* 0.1 V/div */
    PopMenu1_Value[CH2_Probe] = 1;
    for (i = 0; i < 8192; i++) {
        Smpl[i] = 2048 + (i % 200) * 5 - 500;
        Smpl[8192 + i] = 2048 - (i % 97) * 3;
    }
    if (__wrap_Save_Csv(1)) { puts("save failed"); return 1; }
    printf("PopMenu3 %d\n", PopMenu3_Value[SAVE_Csv]);
    return 0;
}
