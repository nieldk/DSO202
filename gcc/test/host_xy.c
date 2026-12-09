/* Host test of xy.c: frames are compared with a framebuffer model. */
#include "Version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint16_t Smpl[2 * 8192];
static s16 kg[] = { 2000 };
s16 *KgA = kg, *KgB = kg;
const uint8_t GK[] = { 4, 4, 4, 4, 4 };
u8 KindA, KindB, GainA, GainB;
void DispStr6x8(u16 x, u16 y, u8 m, u8 *s) { (void)x; (void)y; (void)m; (void)s; }
void xy_plot(u16 n, u8 redraw);
extern u8 xy_egg;

static u16 fb[320][240];
static u16 cx, cy;
static long writes;
void __SetPosi(u16 x, u16 y) { cx = x; cy = y; }
void __SetPixel(u16 c) { fb[cx][cy++] = c; writes++; }
void Clr_WaveWin(u16 c)
{
    int x, y;

    for (x = 7; x < 261; x++)
        for (y = 20; y < 223; y++)
            fb[x][y] = c;
}
void SetColor(u16 b, u16 f) { (void)b; (void)f; }
extern void xy_expect(void);

static u16 model[320][240];

static void expect(u16 n)
{
    int u, v, i;
    long ak = (kg[0] * 4) / GK[0];

    for (u = 0; u < 201; u++)
        for (v = 0; v < 201; v++) {
            u16 c = BLK;
            if (u == 100 || v == 100 || (u % 25 == 0 && v % 25 == 0)) c = GRY;
            else if (u == 0 || v == 0 || u == 200 || v == 200) c = DAR;
            model[34 + u][21 + v] = c;
        }
    for (i = 0; i < n; i++) {
        long x = (((long)Smpl[i] - 2048) * ak) >> 12;
        long y = (((long)Smpl[8192 + i] - 2048) * ak) >> 12;
        x = x < -100 ? -100 : x > 100 ? 100 : x;
        y = y < -100 ? -100 : y > 100 ? 100 : y;
        model[34 + 100 + x][21 + 100 + y] = GRN;
    }
}

int main(void)
{
    int f, i, bad = 0, u, v;
    long last_writes;

    srand(1);
    for (f = 0; f < 40; f++) {
        u16 n = f % 3 == 0 ? 1024 : 2048;

        for (i = 0; i < n; i++) {
            if (f % 5 == 4) {            /* big excursions clamp to the border */
                Smpl[i] = rand() % 4096;
                Smpl[8192 + i] = rand() % 4096;
            } else {                     /* lissajous that moves per frame */
                Smpl[i] = 2048 + (int)(900 * __builtin_sin(i * 0.05 + f * 0.1));
                Smpl[8192 + i] = 2048 + (int)(900 * __builtin_sin(i * 0.07 + f * 0.3));
            }
        }
        if (f == 0) memset(fb, 0x55, sizeof fb);
        last_writes = writes;
        xy_plot(n, f == 0 || f == 20);   /* two full repaints */
        expect(n);
        for (u = 34; u < 235; u++)
            for (v = 21; v < 222; v++)
                if (fb[u][v] != model[u][v]) bad++;
        if (f == 1 || f == 21)
            printf("frame %d: %ld pixel writes\n", f, writes - last_writes);
    }
    {   /* easter egg frames stay inside the plot and fill pixels */
        long g0;
        int g, lit = 0;

        xy_egg = 1;
        for (g = 0; g < 30; g++)
            xy_plot(2048, g == 0);
        for (u = 34; u < 235; u++)
            for (v = 21; v < 222; v++)
                lit += fb[u][v] == GRN;
        xy_egg = 0;
        g0 = lit;
        if (g0 < 100 || g0 > 1500) { printf("FAIL egg lit %ld\n", g0); return 1; }
        printf("egg lit %ld\n", g0);
    }
    if (bad) { printf("FAIL: %d pixels differ\n", bad); return 1; }
    printf("xy ok\n");
    return 0;
}
