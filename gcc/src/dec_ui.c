/* UART readout for the stock DS202 app. Linked in through
   --wrap=Keys_Detect, so no stock source is modified.
   Short press of the PWR key toggles it. 8N1, channel A, auto baud. */
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"
#include "Drive.h"
#include "decode.h"

#define NITEM 16
#define LINE_X 4
#define HEX_Y 205
#define TXT_Y 195

extern void __real_Keys_Detect(void);
extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);
extern u16 Smpl[];

static u8 on;
static dec_item_t it[NITEM];

static void show(u8 *hex, u8 *txt)
{
    SetColor(BLK, YEL);
    DispStr6x8(LINE_X, HEX_Y, PRN, hex);
    DispStr6x8(LINE_X, TXT_Y, PRN, txt);
}

static void poll(void)
{
    static u8 hex[NITEM * 3 + 1], txt[NITEM * 3 + 1];
    static const u8 d[] = "0123456789ABCDEF";
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]];
    u16 thr = (PmaxA + PminA) / 2, spb, above = 0, i, cnt;
    u8 k;

    if (DMA_CH_A->CNDTR)
        return;                          /* capture still running */
    for (i = 0; i < n; i++)
        above += Smpl[i] > thr;
    spb = dec_autobit(Smpl, n, thr);
    for (i = 0; i < NITEM * 3; i++)
        hex[i] = txt[i] = ' ';
    hex[NITEM * 3] = txt[NITEM * 3] = 0;
    if (spb < 3 * 16 || PvppA < 200) {
        hex[0] = 'U'; hex[1] = 'A'; hex[2] = 'R'; hex[3] = 'T';
        hex[5] = '-'; hex[6] = '-';
        show(hex, txt);
        return;
    }
    cnt = dec_uart(Smpl, n, thr, above < n / 2, spb, 8, 0, it, NITEM);
    for (k = 0; k < cnt; k++) {
        u8 b = it[k].data;
        hex[k * 3] = d[b >> 4];
        hex[k * 3 + 1] = d[b & 15];
        txt[k * 3 + 1] = (b >= 32 && b < 127) ? b : '.';
    }
    show(hex, txt);
}

void __wrap_Keys_Detect(void)
{
    static u16 prev;

    __real_Keys_Detect();
    if (KeyIn == K_PWR && prev != K_PWR && !(PopType & PWR_POP)) {
        on ^= 1;
        Beep(50);
    }
    prev = KeyIn;
    if (on)
        poll();
}
