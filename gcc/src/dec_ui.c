/* UART, I2C and SPI readout for the stock DS202 app. Linked in through
   --wrap=Keys_Detect, so no stock source is modified.
   Short press of PWR steps through the presets below, then off.
   UART: ch A, auto baud. I2C: A = SCL, B = SDA. SPI: A = clock, B = data. */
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

enum { K_UART, K_I2C, K_SPI };
typedef struct {
    u8 kind, nbits, parity, cpol, cpha, msb;
    const char *label;
} preset_t;

static const preset_t pre[] = {
    { K_UART, 8, 0, 0, 0, 0, "UART 8N1" },
    { K_UART, 8, 2, 0, 0, 0, "UART 8E1" },
    { K_UART, 8, 1, 0, 0, 0, "UART 8O1" },
    { K_UART, 7, 2, 0, 0, 0, "UART 7E1" },
    { K_I2C,  8, 0, 0, 0, 0, "I2C" },
    { K_SPI,  8, 0, 0, 0, 1, "SPI m0 8" },
    { K_SPI,  8, 0, 0, 1, 1, "SPI m1 8" },
    { K_SPI,  8, 0, 1, 0, 1, "SPI m2 8" },
    { K_SPI,  8, 0, 1, 1, 1, "SPI m3 8" },
    { K_SPI, 16, 0, 0, 0, 1, "SPI m0 16" },
};
#define NPRE (sizeof(pre) / sizeof(pre[0]))
static u8 mode;               /* 0 = off, n = pre[n - 1] */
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
    const char *s = pre[mode - 1].label;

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

static void uart(u16 n, const preset_t *c)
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
    cnt = dec_uart(Smpl, n, thr, above < n / 2, spb, c->nbits, c->parity,
                  it, NITEM);
    for (k = 0; k < cnt; k++) {
        put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put((it[k].flags & DEC_PE) ? '*' : ' ');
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

static void spi(u16 n, const preset_t *c)
{
    u16 k, cnt;

    label();
    if (PvppA < 200 || PvppB < 200) {
        put('-');
        return;
    }
    cnt = dec_spi(Smpl, Smpl + 8192, n, (PmaxA + PminA) / 2,
                  (PmaxB + PminB) / 2, c->cpol, c->cpha, c->msb,
                  c->nbits, 0, it, NITEM);
    for (k = 0; k < cnt; k++) {
        if (c->nbits > 8)
            put_hex(it[k].data >> 8);
        else
            put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put(' ');
    }
}

static void poll(void)
{
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]];
    const preset_t *c;

    if (DMA_CH_A->CNDTR)
        return;                          /* capture still running */
    clear();
    c = &pre[mode - 1];
    if (c->kind == K_UART)
        uart(n, c);
    else if (c->kind == K_I2C)
        i2c(n);
    else
        spi(n, c);
    show();
}

void __wrap_Keys_Detect(void)
{
    static u16 prev;

    __real_Keys_Detect();
    if (KeyIn == K_PWR && prev != K_PWR && !(PopType & PWR_POP)) {
        mode = (mode + 1) % (NPRE + 1);
        Beep(50);
    }
    prev = KeyIn;
    if (mode)
        poll();
}
