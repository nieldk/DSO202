/* XY plot: channel A on x, channel B on y, drawn straight to the wave window.
   The pixels of the last frame are kept as a bitmap in the free part of Smpl
   (capture depth <= 2K), so a frame only touches the pixels that changed. */
#include <stdint.h>
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"
#include "Drive.h"

extern u16 Smpl[];
extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);

#define R 100                 /* 4 divisions of 25 px each way */
#define W (2 * R + 1)
#define WPC 7                 /* 32 rows per word, per column */
#define NW (W * WPC)
#define X0 34                 /* plot origin on the LCD, centred in the wave window */
#define Y0 21
#define MAXPTS 2048

static u8 cur;
u8 xy_egg;                    /* easter egg: a drifting Lissajous in place of the input */
static u16 ph;

/* parabolic sine, phase 0..255, result -R..R */
static s32 sn(u16 p)
{
    s32 v;

    p &= 255;
    v = p < 128 ? (s32)p * (128 - p) : -(s32)(p - 128) * (256 - p);
    return v * R / 4096;
}

static u16 bg(u16 u, u16 v)
{
    if (u == R || v == R || (u % 25 == 0 && v % 25 == 0))
        return GRY;
    if (u == 0 || v == 0 || u == W - 1 || v == W - 1)
        return DAR;
    return BLK;
}

static void put(u16 u, u16 v, u16 col)
{
    __SetPosi(X0 + u, Y0 + v);
    __SetPixel(col);
}

static void grid(void)
{
    u16 i;

    Clr_WaveWin(BLK);
    for (i = 0; i < W; i++) {
        put(0, i, DAR); put(W - 1, i, DAR);
        put(i, 0, DAR); put(i, W - 1, DAR);
    }
    for (i = 0; i < W; i++) {
        put(R, i, GRY);
        put(i, R, GRY);
    }
    for (i = 0; i <= 8; i++) {
        u16 j;

        for (j = 0; j <= 8; j++)
            put(i * 25, j * 25, GRY);
    }
    SetColor(BLK, YEL);
    DispStr6x8(9, 210, PRN, (u8 *)"XY");
    DispStr6x8(9, 198, PRN, (u8 *)"X=A");
    DispStr6x8(9, 186, PRN, (u8 *)"Y=B");
}

/* Plot the first n samples (n <= MAXPTS). redraw repaints the window first. */
void xy_plot(u16 n, u8 redraw)
{
    u32 *base = (u32 *)(((uintptr_t)&Smpl[2048] + 3) & ~(uintptr_t)3);
    u32 *old = base + (cur ? NW : 0), *nw = base + (cur ? 0 : NW);
    s32 ak = (KgA[KindA] * 4) / GK[GainA + 5 * KindA];
    s32 bk = (KgB[KindB] * 4) / GK[GainB + 5 * KindB];
    u16 i, w;

    if (n > MAXPTS)
        n = MAXPTS;
    if (redraw) {
        grid();
        for (w = 0; w < NW; w++)
            old[w] = 0;
    }
    for (w = 0; w < NW; w++)
        nw[w] = 0;
    if (xy_egg) {
        n = 400;
        ph += 3;
    }
    for (i = 0; i < n; i++) {
        s32 x = (((s32)Smpl[i] - 2048) * ak) >> 12;
        s32 y = (((s32)Smpl[8192 + i] - 2048) * bk) >> 12;

        if (xy_egg) {
            u16 t = i * 256 / 400;

            x = sn(3 * t + ph);
            y = sn(2 * t);
        }

        x = x < -R ? -R : x > R ? R : x;
        y = y < -R ? -R : y > R ? R : y;
        x += R;
        y += R;
        nw[x * WPC + (y >> 5)] |= 1UL << (y & 31);
    }
    for (w = 0; w < NW; w++) {
        u32 d = old[w] ^ nw[w];
        u16 u, v;
        u8 b;

        if (!d)
            continue;
        u = w / WPC;
        for (b = 0; b < 32; b++) {
            if (!(d & (1UL << b)))
                continue;
            v = (w % WPC) * 32 + b;
            put(u, v, (nw[w] >> b) & 1 ? GRN : bg(u, v));
        }
    }
    cur ^= 1;
    if (xy_egg) {
        SetColor(BLK, YEL);
        DispStr6x8(60, 210, PRN, (u8 *)"You got rickrolled");
    }
}
