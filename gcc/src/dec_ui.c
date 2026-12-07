/* UART, I2C and SPI readout for the stock DS202 app. Linked in through
   --wrap=Keys_Detect, so no stock source is modified.
   Short press of PWR cycles off, UART, I2C, SPI.
   UART: ch A, 8N1, auto baud. I2C: A = SCL, B = SDA.
   SPI: A = clock, B = data, mode 0, MSB first, 8 bits. */
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"
#include "Drive.h"
#include "decode.h"

#define NITEM 16
#define COLS 48
#define LINE_X 4
#define HEX_Y 205
#define TXT_Y 195

extern void __real_Keys_Detect(void);
extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);
extern u16 Smpl[];

static const char *const name[] = { "", "UART", "I2C", "SPI" };
static u8 mode;
static dec_item_t it[NITEM];
static u8 hex[COLS + 1], txt[COLS + 1];
static u8 pos;

static void put(u8 c)
{
    if (pos < COLS)
        hex[pos++] = c;
}

static void put_hex(u8 v)
{
    static const u8 d[] = "0123456789ABCDEF";

    put(d[v >> 4]);
    put(d[v & 15]);
}

static void put_txt(u8 at, u8 v)
{
    if (at < COLS)
        txt[at] = (v >= 32 && v < 127) ? v : '.';
}

static void clear(void)
{
    u8 i;

    for (i = 0; i < COLS; i++)
        hex[i] = txt[i] = ' ';
    hex[COLS] = txt[COLS] = 0;
    pos = 0;
}

static void label(void)
{
    const char *s = name[mode];

    while (*s)
        put(*s++);
    put(' ');
}

static void show(void)
{
    SetColor(BLK, YEL);
    DispStr6x8(LINE_X, HEX_Y, PRN, hex);
    DispStr6x8(LINE_X, TXT_Y, PRN, txt);
}

static void uart(u16 n)
{
    u16 thr = (PmaxA + PminA) / 2, i, above = 0, spb, cnt, k;

    for (i = 0; i < n; i++)
        above += Smpl[i] > thr;
    spb = dec_autobit(Smpl, n, thr);
    label();
    if (spb < 3 * 16 || PvppA < 200) {
        put('-');
        return;
    }
    cnt = dec_uart(Smpl, n, thr, above < n / 2, spb, 8, 0, it, NITEM);
    for (k = 0; k < cnt; k++) {
        put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put(' ');
    }
}

static void i2c(u16 n)
{
    u16 k, cnt;

    if (PvppA < 200 || PvppB < 200) {
        label();
        put('-');
        return;
    }
    cnt = dec_i2c(Smpl, Smpl + 8192, n, (PmaxA + PminA) / 2,
                  (PmaxB + PminB) / 2, it, NITEM);
    label();
    for (k = 0; k < cnt; k++) {
        u8 f = it[k].flags;

        if (f & I2C_START) {
            put('S');
        } else if (f & I2C_STOP) {
            put('P');
        } else {
            put_txt(pos, it[k].data);
            put_hex(it[k].data);
            if (f & I2C_ADDR)
                put((it[k].data & 1) ? 'R' : 'W');
            if (f & I2C_NACK)
                put('!');
        }
        put(' ');
    }
}

static void spi(u16 n)
{
    u16 k, cnt;

    label();
    if (PvppA < 200 || PvppB < 200) {
        put('-');
        return;
    }
    cnt = dec_spi(Smpl, Smpl + 8192, n, (PmaxA + PminA) / 2,
                  (PmaxB + PminB) / 2, 0, 0, 1, 8, 0, it, NITEM);
    for (k = 0; k < cnt; k++) {
        put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put(' ');
    }
}

static void poll(void)
{
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]];

    if (DMA_CH_A->CNDTR)
        return;                          /* capture still running */
    clear();
    if (mode == 1)
        uart(n);
    else if (mode == 2)
        i2c(n);
    else
        spi(n);
    show();
}

void __wrap_Keys_Detect(void)
{
    static u16 prev;

    __real_Keys_Detect();
    if (KeyIn == K_PWR && prev != K_PWR && !(PopType & PWR_POP)) {
        mode = (mode + 1) & 3;
        Beep(50);
    }
    prev = KeyIn;
    if (mode)
        poll();
}
