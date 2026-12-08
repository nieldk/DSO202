/* About screen drawn in code. Linked in through --wrap=Open_Bmp, which the
   stock About menu entry calls to load ABOUT_F.BMP from the USB disk. */
#include "Version.h"
#include "Menu.h"
#include "Draw.h"

extern u8 APP_VERSION[];
extern u32 _ebss, _estack;

/* Fill the unused stack area once; the About screen reports how much of it
   the stock code and the decoders have touched since. */
void stack_paint(void)
{
    static u8 done;
    u32 *p = &_ebss, *sp;

    if (done)
        return;
    done = 1;
    __asm volatile("mov %0, sp" : "=r"(sp));
    for (; p < sp - 16; p++)
        *p = 0xA5A5A5A5;
}

static u16 stack_peak(void)
{
    u32 *p = &_ebss;

    while (p < &_estack && *p == 0xA5A5A5A5)
        p++;
    return (u8 *)&_estack - (u8 *)p;
}

#define X0 7                  /* wave window: x 7..260, y 20..222 */
#define W 254

static void line(u8 y, u16 col, const u8 *s)
{
    u8 buf[32], n = 0;

    while (s[n] && n < 31) {
        buf[n] = s[n];
        n++;
    }
    buf[n] = 0;
    SetColor(BLK, col);
    DispStr(X0 + (W - 8 * n) / 2, y, PRN, buf);
}

u8 __wrap_Open_Bmp(u8 n)
{
    u8 ver[32] = "APP ", i = 4, j;
    static const char date[] = __DATE__;

    Clear_Label_L(DAR);
    Clr_WaveWin(BLK);
    Draw_RECT(CYN, X0, 20, 203, W, 2);
    for (j = 0; APP_VERSION[j] && i < 12; j++)
        ver[i++] = APP_VERSION[j];
    ver[i++] = ' ';
    for (j = 0; date[j] && i < 31; j++)
        ver[i++] = date[j];
    ver[i] = 0;
    line(190, WHT, "DS202 Oscilloscope");
    line(170, CYN, "Phreakbyte edition");
    line(146, WHT, ver);
    line(126, GRY, "github.com/nieldk/DSO202");
    line(110, GRY, "sec1.dk");
    line(80, GRN, "Decoders: UART I2C SPI FFT");
    line(64, GRY, "PWR key: next decoder");
    {
        u8 b[32] = "Stack peak ", n = 11, t[5], k = 0;
        u16 v = stack_peak(), tot = (u8 *)&_estack - (u8 *)&_ebss;

        do { t[k++] = '0' + v % 10; v /= 10; } while (v);
        while (k) b[n++] = t[--k];
        b[n++] = '/';
        v = tot;
        do { t[k++] = '0' + v % 10; v /= 10; } while (v);
        while (k) b[n++] = t[--k];
        b[n] = 0;
        line(48, GRY, b);
    }
    line(30, GRY, "M key: close");
    return 0;
}
