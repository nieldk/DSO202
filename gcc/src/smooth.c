/* Capture smoothing. A 1-2-1 filter runs once on the sample buffers when the
   DMA has delivered the whole capture, before the stock code draws or measures
   it. Linked in through the Process wrapper in dec_ui.c. NOISE_PASSES = 0 off. */
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "DS202V2_0.h"

#ifndef NOISE_PASSES
#define NOISE_PASSES 1
#endif

static u8 done;

void smooth_reset(void)
{
    done = 0;
}

static void pass(u16 *s, u16 n)
{
    u16 i, p = s[0], c = s[1];

    for (i = 1; i + 1 < n; i++) {
        u16 x = s[i + 1];

        s[i] = (p + 2 * c + x + 2) >> 2;
        p = c;                  /* unfiltered neighbour */
        c = x;
    }
}

void smooth_capture(void)
{
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]], k;

    if (done || DMA_CH_A->CNDTR)
        return;
    done = 1;
    for (k = 0; k < NOISE_PASSES; k++) {
        pass(Smpl, n);
        pass(Smpl + 8192, n);
    }
}
