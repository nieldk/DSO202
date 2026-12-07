/* UART, I2C and SPI readout for the stock DS202 app. Linked in through
   --wrap=Keys_Detect, so no stock source is modified.
   Short press of PWR steps through the presets below, then off.
   UART: ch A, auto baud. I2C: A = SCL, B = SDA. SPI: A = clock, B = data.
   FFT: ch A, peak frequencies, needs capture depth <= 4K. */
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"
#include "Drive.h"
#include "decode.h"
#include "fft.h"

#define NITEM 16
#define COLS 48
#define LINE_X 4
#define HEX_Y 205
#define TXT_Y 195

extern void __real_Keys_Detect(void);
extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);
extern u16 Smpl[];
extern volatile u32 SysCnt;   /* ms, wraps at 1000 */
#define HOLD_MS 1500
extern uc16 PSC[], ARR[];   /* stock sample timer tables */

#define TIM_CLK 144000000UL   /* Fs = TIM_CLK / (PSC * ARR), matches the 25 px/div scale */
#define FS_MIN_BASE 3         /* faster timebases are interleaved or interpolated */

enum { K_UART, K_I2C, K_SPI, K_FFT };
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
    { K_FFT,  0, 0, 0, 0, 0, "FFT 512" },
};
#define NPRE (sizeof(pre) / sizeof(pre[0]))
static u8 found;              /* last decode produced data */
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

static void put_num(u32 v)
{
    u8 t[10], n = 0;

    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v && n < 10);
    while (n)
        put(t[--n]);
}

/* Real sample rate in Hz, 0 for the interleaved or interpolated timebases */
static u32 fs_of(void)
{
    u8 b = PopMenu1_Value[TIM_Base];

    return b < FS_MIN_BASE ? 0 : TIM_CLK / ((u32)PSC[b] * ARR[b]);
}

/* Baud from the measured bit time, snapped to a standard rate within 3% */
static u32 baud_of(u16 spb16)
{
    static const u32 std[] = { 1200, 2400, 4800, 9600, 14400, 19200, 38400,
                               57600, 115200, 230400, 460800, 921600 };
    u32 fs = fs_of(), v;
    u8 i;

    if (!fs)
        return 0;
    v = (fs * 16 + spb16 / 2) / spb16;
    for (i = 0; i < sizeof(std) / sizeof(std[0]); i++)
        if (v * 100 >= std[i] * 97 && v * 100 <= std[i] * 103)
            return std[i];
    return v;
}

static void show(void)
{
    SetColor(BLK, YEL);
    DispStr6x8(LINE_X, HEX_Y, PRN, hex);
    DispStr6x8(LINE_X, TXT_Y, PRN, txt);
}

/* Why a UART decode gave nothing: bit time in 1/16 samples, Vpp in ADC
   counts, sample rate in kHz, depth, decode count */
static void diag(u16 spb, u16 n)
{
    static u16 runs;

    put(' ');
    put('s'); put_num(spb);
    put(' '); put('v'); put_num(PvppA);
    put(' '); put('f'); put_num(fs_of() / 1000);
    put(' '); put('n'); put_num(n);
    put(' '); put('r'); put_num(++runs);
}

static void uart(u16 n, const preset_t *c)
{
    u16 thr = (PmaxA + PminA) / 2, i, above = 0, spb, cnt, k;
    u32 v;

    for (i = 0; i < n; i++)
        above += Smpl[i] > thr;
    spb = dec_autobit(Smpl, n, thr);
    label();
    if (spb < 3 * 16 || PvppA < 200) {
        put('-');
        diag(spb, n);
        return;
    }
    if ((v = baud_of(spb))) {
        put_num(v);
        put(' ');
    }
    cnt = dec_uart(Smpl, n, thr, above < n / 2, spb, c->nbits, c->parity,
                  it, NITEM);
    found = cnt > 0;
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
    found = cnt > 0;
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
    found = cnt > 0;
    for (k = 0; k < cnt; k++) {
        if (c->nbits > 8)
            put_hex(it[k].data >> 8);
        else
            put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put(' ');
    }
}

/* Frequency in 0.01 Hz as 12.3k, 4.56k, 789.0 or 1.23M */
static void put_freq(u32 f)
{
    if (f >= 100000000UL) {
        put_num(f / 100000000UL); put('.');
        put_num((f / 1000000UL) % 100 / 10); put_num((f / 1000000UL) % 10);
        put('M');
    } else if (f >= 100000UL) {
        put_num(f / 100000UL); put('.');
        put_num((f / 10000UL) % 10); put_num((f / 1000UL) % 10);
        put('k');
    } else {
        put_num(f / 100); put('.'); put_num((f / 10) % 10);
    }
}

/* Needs depth <= 4K: the unused upper half of channel A holds the workspace */
static void fft(void)
{
    static u32 f[3];
    u32 fs = fs_of();
    u8 n, k;

    label();
    if (PopMenu1_Value[WIN_Depth] > 2 || !fs || PopMenu1_Value[TIM_Base] > 11 ||
        PvppA < 200) {
        put('-');
        return;
    }
    fft_spectrum(Smpl, (int16_t *)&Smpl[4096], (int16_t *)&Smpl[5120]);
    n = fft_peaks((int16_t *)&Smpl[4096], fs, f, 3);
    for (k = 0; k < n; k++) {
        put_freq(f[k]);
        put(' ');
    }
}

static u32 age = HOLD_MS;     /* ms since the last decode */

static void poll(void)
{
    static u32 last;
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]];
    const preset_t *c;
    u32 now = SysCnt;

    if (DMA_CH_A->CNDTR)
        return;                          /* capture still running */
    age += (now + 1000 - last) % 1000;
    last = now;
    if (age < HOLD_MS)
        return;                          /* keep the text readable */
    age = 0;
    found = 0;
    clear();
    c = &pre[mode - 1];
    if (c->kind == K_UART)
        uart(n, c);
    else if (c->kind == K_FFT)
        fft();
    else if (c->kind == K_I2C)
        i2c(n);
    else
        spi(n, c);
}

/* Process restarts the capture right after it completes, so decode here,
   while the finished buffer is still intact. */
extern void __real_ADC_Start(void);
void __wrap_ADC_Start(void)
{
    found = 0;
    if (mode) {
        poll();
        if (found) {             /* data collected: stop and keep the screen */
            Status = STOP;
            Update_Status();
            return;
        }
    }
    __real_ADC_Start();
}

void __wrap_Keys_Detect(void)
{
    static u16 prev;

    __real_Keys_Detect();
    if (KeyIn == K_PWR && prev != K_PWR && !(PopType & PWR_POP)) {
        mode = (mode + 1) % (NPRE + 1);
        clear();
        age = HOLD_MS;
        Beep(50);
    }
    prev = KeyIn;
    if (mode) {
        poll();
        show();      /* redraw every pass, after __DrawWindow */
    }
}
