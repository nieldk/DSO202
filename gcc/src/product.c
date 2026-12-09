/* Product Info page. Linked in through
   --wrap=Product_Pop. The page reuses the About screen handling: About_Flag
   blocks the waveform refresh and leaves the M key to close it. */
#include "Version.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"

extern u8 About_Flag;
extern u8 APP_VERSION[];
extern u32 Info(u8 Item);      /* I2C.c, not in a header */

#define X0   7                /* wave window: x 7..260, y 20..222 */
#define W    254
#define VX   (X0 + 8 + 9 * 8) /* value column */
#define Y0   191
#define PITCH 15

static const char hex[] = "0123456789ABCDEF";

/* copy a BIOS string, only if it points into flash or RAM */
static void bstr(u8 *d, u32 p)
{
    const u8 *s = (const u8 *)p;
    u8 i = 0;

    if ((p >= 0x08000000 && p < 0x08040000) ||
        (p >= 0x20000000 && p < 0x2000A000) ||
        (p >= 0x10000000 && p < 0x10002000))
        while (i < 20 && s[i] >= ' ' && s[i] < 0x7F) {
            d[i] = s[i];
            i++;
        }
    if (!i)
        d[i++] = '?';
    d[i] = 0;
}

static u8 *num(u8 *d, u32 v)
{
    u8 t[10], n = 0;

    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (n)
        *d++ = t[--n];
    *d = 0;
    return d;
}

static void unit(u8 *d, u32 v, const char *u)
{
    d = num(d, v);
    *d++ = ' ';
    while ((*d++ = *u++))
        ;
}

static void row(u8 r, const char *lab, const u8 *val)
{
    u8 y = Y0 - PITCH * r;

    SetColor(BLK, CYN);
    DispStr(X0 + 8, y, PRN, (u8 *)lab);
    SetColor(BLK, WHT);
    DispStr(VX, y, PRN, (u8 *)val);
}

static void page(void)
{
    u8 s[24], i;
    u32 v;
    const u8 *id = (const u8 *)0x1FFFF7AC;      /* STM32F30x 96 bit unique ID */

    Clear_Label_L(DAR);
    Clr_WaveWin(BLK);
    Draw_RECT(CYN, X0, 20, 203, W, 2);
    SetColor(BLK, YEL);
    DispStr(X0 + 8, 206, PRN, (u8 *)"DS202 System Info");
    for (i = 0; APP_VERSION[i] && i < 8; i++)   /* version and slot */
        s[i] = APP_VERSION[i];
    s[i++] = ' ';
    s[i++] = 'A';
    s[i++] = 'P';
    s[i++] = 'P';
    s[i++] = '0' + APPNO;
    s[i] = 0;
    SetColor(BLK, WHT);
    DispStr(X0 + 8 + 18 * 8, 206, PRN, s);

    bstr(s, __Info(PROD));  row(0, "Product", s);
    bstr(s, __Info(SCH));   row(1, "Hardware", s);
    bstr(s, __Info(MCU));   row(2, "MCU", s);
    bstr(s, __Info(LCD));   row(3, "LCD", s);
    bstr(s, __Info(DFU));   row(4, "DFU", s);
    bstr(s, __Info(DISK));  row(5, "Disk", s);
    v = (u32)__Info(SECTOR) * __Info(AMOUNT);
    unit(s, v / 1024, "KB");  row(6, "Capacity", s);
    v = __Info(DEV_SN);
    for (i = 0; i < 8; i++)
        s[i] = hex[(v >> (28 - 4 * i)) & 15];
    s[8] = 0;
    row(7, "Serial", s);
    unit(s, *(volatile const u16 *)0x1FFFF7CC, "KB");
    row(8, "Flash", s);
    for (i = 0; i < 12; i++)                    /* UID on two rows */
        s[i] = hex[(id[i / 2] >> (i & 1 ? 0 : 4)) & 15];
    s[12] = 0;
    row(9, "UID", s);
    for (i = 0; i < 12; i++)
        s[i] = hex[(id[6 + i / 2] >> (i & 1 ? 0 : 4)) & 15];
    row(10, "", s);
    unit(s, Info(P_VBAT), "mV");
    row(11, "Battery", s);
}

/* The key handler calls List_Pop right after Show_PopMenu, which would show
   the stale popup buffer. Skip that one call. */
static u8 skip;

void prod_idle(void)
{
    skip = 0;
}

extern void __real_List_Pop(void);
void __wrap_List_Pop(void)
{
    if (skip)
        skip = 0;
    else
        __real_List_Pop();
}

void __wrap_Product_Pop(u8 *Str, u16 X, u16 Y, u16 H, u16 Wd)
{
    (void)Str; (void)X; (void)Y; (void)H; (void)Wd;
    skip = 1;
    if (About_Flag) {                           /* M key again: close */
        About_Flag = 0;
        ClosePop();                             /* stock popup close: hide the popup layer */
        Label_Flag |= UPD;
        Update_Label();
        return;
    }
    ClosePop();
    About_Flag = 1;
    page();
}
