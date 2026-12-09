/* UART, I2C and SPI readout for the stock DS202 app. Linked in through
   --wrap=Keys_Detect, so no stock source is modified.
   Short press of PWR steps through the presets below, then off.
   UART: ch A, auto baud. I2C: A = SCL, B = SDA. SPI: A = clock, B = data.
   FFT: ch A, peak frequencies, needs capture depth <= 4K.
   XY: A on x, B on y in the wave window, needs capture depth <= 2K. */
#include "Version.h"
#include "Process.h"
#include "Menu.h"
#include "Draw.h"
#include "BIOS.h"
#include "Drive.h"
#include "decode.h"
#include "fft.h"

#define NITEM 12
#define COLS 40
#define LINE_X 4
#define HEAD_Y 215            /* direct-draw fallback rows */
#define HEX_Y 205
#define TXT_Y 195
/* popup: OpenPop(x, y, height, width), rows count from the bottom */
#define PX 8                  /* PX + PW < 251, the width with the menu open */
#define PY 6
#define PH 56                 /* multiple of 8: word aligned popup columns */
#define PW 236
#define ROW_TXT 2
#define ROW_HEX 14
#define ROW_HEAD 26
#define SHOWN 38              /* characters that fit in the popup */

extern void __real_Keys_Detect(void);
extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);
extern u16 Smpl[];
extern u8 About_Flag;
extern void smooth_capture(void);
extern void stack_paint(void);
extern void smooth_reset(void);
extern void prod_idle(void);
extern void xy_plot(u16 n, u8 redraw);
extern u8 xy_egg;
extern void __real___DrawWindow(u8 *vram);
extern volatile u32 SysCnt;   /* ms, wraps at 1000 */
#define HOLD_MS 1500
#define MIN_VPP 48            /* ADC counts, idle noise measures 8 to 15 */
extern uc16 PSC[], ARR[];   /* stock sample timer tables */

#define TIM_CLK 144000000UL   /* Fs = TIM_CLK / (PSC * ARR), matches the 25 px/div scale */
#define FS_MIN_BASE 3         /* faster timebases are interleaved or interpolated */

enum { K_UART, K_I2C, K_SPI, K_FFT, K_XY };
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
    { K_XY,   0, 0, 0, 0, 0, "XY" },
};
#define NPRE (sizeof(pre) / sizeof(pre[0]))
static u8 found;              /* last decode produced data */
static u8 fmt;                /* this decode may rewrite the shown text */
static u32 age = HOLD_MS;     /* ms since the shown text was rewritten */
static u8 mode;               /* 0 = off, n = pre[n - 1] */
static dec_item_t it[NITEM];
static u8 head[COLS + 1], hex[COLS + 1], txt[COLS + 1];
static u8 *dst = head;       /* put() target: head first, then data */
static u8 pos;
static u8 shown;             /* popup is up to date and visible */
static u16 v0, v1;           /* sample range drawn in the popup strips */

static void put(u8 c)
{
    if (pos < COLS)
        dst[pos++] = c;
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
        head[i] = hex[i] = txt[i] = ' ';
    head[COLS] = hex[COLS] = txt[COLS] = 0;
    dst = head;
    pos = 0;
}

/* header text is done, following put() calls fill the data row */
static void data(void)
{
    dst = hex;
    pos = 0;
}

/* sample range that frames the decoded items */
static void view(u16 n, u16 cnt)
{
    u32 a, b, w;

    v0 = 0;
    v1 = n;
    if (!cnt)
        return;
    a = it[0].pos;
    b = it[cnt - 1].pos;
    w = cnt > 1 ? (b - a) / (cnt - 1) : 40;
    v0 = a > w / 4 ? a - w / 4 : 0;
    v1 = b + w + w / 4;
    if (v1 > n)
        v1 = n;
    if (v1 < v0 + 64)
        v1 = v0 + 64 < n ? v0 + 64 : n;
}

static void label(void)
{
    const char *s = pre[mode - 1].label;

    clear();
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
    DispStr6x8(LINE_X, HEAD_Y, PRN, head);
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

/* Lengths of the first runs after the first edge, for a failed UART decode */
static void runs(u16 n, u16 thr)
{
    u16 i, run = 0;
    u8 cnt = 0, lvl = Smpl[0] > thr, first = 1;

    for (i = 1; i < n && cnt < 12; i++) {
        if ((Smpl[i] > thr) == lvl) {
            run++;
            continue;
        }
        if (!first) {
            put_num(run + 1);
            put(' ');
            cnt++;
        }
        first = 0;
        lvl = !lvl;
        run = 0;
    }
}

static u8 latch;              /* a failed strong capture stays shown */

/* Frames in it[] that are not breaks. A break only counts next to a real
   frame: with the wrong polarity, a long idle looks like one. */
static u16 frames(u16 cnt)
{
    u16 k, r = 0;

    for (k = 0; k < cnt; k++)
        r += !(it[k].flags & DEC_BRK);
    return r;
}

static void uart(u16 n, const preset_t *c)
{
    u16 thr = (PmaxA + PminA) / 2, i, above = 0, spb, cnt, k;
    u8 inv;
    u32 v;

    for (i = 0; i < n; i++)
        above += Smpl[i] > thr;
    spb = dec_autobit(Smpl, n, thr);
    if (spb < 3 * 16 || PvppA < MIN_VPP) {
        if (fmt && !latch) {
            label();
            put('-');
            diag(spb, n);
        }
        return;
    }
    inv = above < n / 2;                 /* idle level by majority */
    cnt = frames(dec_uart(Smpl, n, thr, inv, spb, c->nbits, c->parity, it, NITEM));
    /* a long quiet stretch can fool the majority: the polarity with more
       valid frames wins, ties keep the majority guess */
    k = frames(dec_uart(Smpl, n, thr, !inv, spb, c->nbits, c->parity, it, NITEM));
    if (k > cnt)
        inv = !inv;
    cnt = dec_uart(Smpl, n, thr, inv, spb, c->nbits, c->parity, it, NITEM);
    if (!frames(cnt))
        cnt = 0;
    found = cnt > 0;
    if (!found && PvppA >= MIN_VPP)
        fmt = 1;                         /* a real signal that fails: show why */
    if (!found && !fmt)
        return;
    view(n, cnt);
    label();
    latch = !found;
    if (!found) {
        put('-');
        diag(spb, n);
        data();
        put('t'); put_num(thr);
        put(' '); put('a'); put_num(above);
        put(' '); put('i'); put_num(inv);
        dst = txt;
        pos = 0;
        runs(n, thr);
        return;
    }
    if ((v = baud_of(spb))) {
        put_num(v);
        put(' ');
    }
#ifdef RUNS_HEAD
    runs(n, thr);                        /* first run lengths, to check the sync */
#endif
    data();
    for (k = 0; k < cnt; k++) {
        put_txt(pos + 1, it[k].data);
        put_hex(it[k].data);
        put((it[k].flags & DEC_BRK) ? '!' : (it[k].flags & DEC_PE) ? '*' : ' ');
    }
}

static void i2c(u16 n)
{
    u16 k, cnt;

    if (PvppA < MIN_VPP || PvppB < MIN_VPP) {
        if (fmt) {
            label();
            put('-');
        }
        return;
    }
    cnt = dec_i2c(Smpl, Smpl + 8192, n, (PmaxA + PminA) / 2,
                  (PmaxB + PminB) / 2, it, NITEM);
    found = cnt > 0;
    if (!found && !fmt)
        return;
    view(n, cnt);
    label();
    data();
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

    if (PvppA < MIN_VPP || PvppB < MIN_VPP) {
        if (fmt) {
            label();
            put('-');
        }
        return;
    }
    cnt = dec_spi(Smpl, Smpl + 8192, n, (PmaxA + PminA) / 2,
                  (PmaxB + PminB) / 2, c->cpol, c->cpha, c->msb,
                  c->nbits, 0, it, NITEM);
    found = cnt > 0;
    if (!found && !fmt)
        return;
    view(n, cnt);
    label();
    data();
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

    if (!fmt)
        return;
    label();
    if (PopMenu1_Value[WIN_Depth] > 2 || !fs || PopMenu1_Value[TIM_Base] > 11 ||
        PvppA < MIN_VPP) {
        const char *why = PopMenu1_Value[WIN_Depth] > 2 ? "d>4K" :
                          PopMenu1_Value[TIM_Base] > 11 ? "t>5ms" :
                          !fs ? "t<10us" : "low";

        while (*why)
            put(*why++);
        return;
    }
    fft_spectrum(Smpl, (int16_t *)&Smpl[4096], (int16_t *)&Smpl[5120]);
    n = fft_peaks((int16_t *)&Smpl[4096], fs, f, 3);
    data();
    for (k = 0; k < n; k++) {
        put_freq(f[k]);
        put(' ');
    }
}

#ifndef POPUP
#define POPUP 1               /* 0: always draw direct on the screen */
#endif
#define BLOCKING (LIST_POP | DAILOG_POP | PWR_POP | FILE_POP | MENU_POP)

static void row(u8 y, const u8 *s)
{
    u8 b[SHOWN + 1], i;

    for (i = 0; i < SHOWN; i++)
        b[i] = s[i];
    b[SHOWN] = 0;
    Pop_STR6x8(6, y, PRN, b);
}

/* One logic strip: high level on row rhi, low on rlo, vertical edge between */
static void strip(const u16 *smp, u16 n, s32 thr, u8 rhi, u8 rlo, u8 col)
{
    u16 c, i, a, b;
    u8 hi, lo, r;

    for (c = 0; c < PW - 2; c++) {
        a = v0 + (u32)(v1 - v0) * c / (PW - 2);
        b = v0 + (u32)(v1 - v0) * (c + 1) / (PW - 2);
        if (a >= n)
            a = n - 1;
        if (b <= a)
            b = a + 1;
        if (b > n)
            b = n;
        hi = lo = 0;
        for (i = a; i < b; i++) {
            if (smp[i] > thr)
                hi = 1;
            else
                lo = 1;
        }
        Pop_STR6x8(1 + c, lo ? rlo : rhi, PRN, (u8 *)"");
        for (r = lo ? rlo : rhi; r <= (hi ? rhi : rlo); r++)
            PopPixel(col);
    }
}

/* Dark popup with the capture strips and the decoded text, composed by
   __DrawWindow like the stock dialogs, so the window repaint cannot erase it. */
static void render(u16 n)
{
    u8 kind = pre[mode - 1].kind;

    PopColor(DAR, WHT);
    OpenPop(PX, PY, PH, PW, COVER);
    row(ROW_HEAD, head);
    row(ROW_HEX, hex);
    row(ROW_TXT, txt);
    if (kind == K_I2C || kind == K_SPI) {
        strip(Smpl, n, (PmaxA + PminA) / 2, 53, 48, 2);          /* A: cyan */
        strip(Smpl + 8192, n, (PmaxB + PminB) / 2, 45, 40, 4);   /* B: yellow */
    } else {
        strip(Smpl, n, (PmaxA + PminA) / 2, 52, 42, 2);
    }
    ParamTab[POPF] = SHOW;
    shown = 1;
}

/* direct drawing when the popup layer is taken or disabled */
static u8 direct(void)
{
    return !POPUP || (PopType & DEMO_POP);
}

static u8 redo;               /* decode the frozen capture again */
static u8 xy_dirty = 1;
static u32 egg_ms, egg_t;     /* easter egg run time */       /* the XY window needs a full repaint */

/* Decode every finished capture. The shown text is only rewritten when data
   was found or HOLD_MS has passed, so failure numbers stay readable.
   Returns 1 when a capture was decoded. */
static u8 poll(void)
{
    static u32 last;
    u16 n = DEPTH[PopMenu1_Value[WIN_Depth]];
    const preset_t *c;
    u32 now = SysCnt;

    if (DMA_CH_A->CNDTR)
        return 0;                        /* capture still running */
    age += (now + 1000 - last) % 1000;
    last = now;
    fmt = age >= HOLD_MS;
    found = 0;
    v0 = 0;
    v1 = n;
    c = &pre[mode - 1];
    if (c->kind == K_XY) {
        if (PopMenu1_Value[WIN_Depth] > 1)
            return 0;
        if (xy_egg) {                    /* stops after 10 s */
            egg_ms += (now + 1000 - egg_t) % 1000;
            egg_t = now;
            if (egg_ms >= 10000) {
                xy_egg = 0;
                xy_dirty = 1;
            }
        }
        if (PopType & (BLOCKING | DEMO_POP)) {
            xy_dirty = 1;                /* the window is repainted by the stock code */
        } else {
            xy_plot(n, xy_dirty);
            xy_dirty = 0;
        }
        return 1;
    }
    if (c->kind == K_UART)
        uart(n, c);
    else if (c->kind == K_FFT)
        fft();
    else if (c->kind == K_I2C)
        i2c(n);
    else
        spi(n, c);
    if (!found && !fmt)
        return 1;                        /* keep the shown result */
    age = 0;
    if (direct())
        return 1;                        /* demo window owns the popup layer */
    if (PopType & BLOCKING)
        shown = 0;
    else
        render(n);
    return 1;
}

/* Process restarts the capture right after it completes, so decode here,
   while the finished buffer is still intact. */
extern void __real_ADC_Start(void);
static u8 in_proc;           /* ADC_Start is called from Process */

/* capture depth index a mode wants: FFT 4K, XY 2K, the rest 8K */
static u8 want(u8 m)
{
    u8 k = m ? pre[m - 1].kind : K_UART;

    return k == K_FFT ? 2 : k == K_XY ? 1 : 3;
}

/* FFT needs 4K, the decoders want 8K. Skipped while stopped: the frozen data has the old depth. */
static void set_depth(u8 d)
{
    u16 n = DEPTH[d];

    if (Status == STOP || PopMenu1_Value[WIN_Depth] == d)
        return;
    PopMenu1_Value[WIN_Depth] = d;
    switch (PopMenu1_Value[WIN_T0]) {   /* same window rule as the stock Depth menu */
    case 0: PopMenu1_Value[WIN_Posi] = 0; break;
    case 1: PopMenu1_Value[WIN_Posi] = n / 2; break;
    default: PopMenu1_Value[WIN_Posi] = n - 305; break;
    }
    __real_ADC_Start();
}

void dec_proc(u8 on)
{
    in_proc = on;
}

/* __DrawWindow reads PWx1 * PHx2 / 4 bytes of the popup buffer and loops
   forever if PHx2 is not a multiple of 8. Hide a popup that would overrun. */
void guard_pop(void)
{
    u32 h = ParamTab[PHx2];

    if (!(ParamTab[POPF] & P_HID) &&
        (!h || (h & 7) || (u32)ParamTab[PWx1] * h / 4 > 8192 - 1400))
        ParamTab[POPF] = P_HID;
}

#ifndef TRACE_BUILD
extern void __real_Process(void);
void __wrap_Process(void)
{
    in_proc = 1;
    smooth_capture();
    __real_Process();
    in_proc = 0;
    guard_pop();
}
#endif

/* Menu and key code also restart the capture. Decoding there would draw the
   popup while a stock menu owns the popup layer, so only Process decodes. */
void __wrap_ADC_Start(void)
{
    found = 0;
    smooth_reset();
    if (mode && in_proc) {
        poll();
        if (found) {             /* data collected: stop and keep the screen */
            Status = STOP;
            Update_Status();
            return;
        }
    }
    __real_ADC_Start();
}

#ifndef TRACE_BUILD
/* XY mode: the stock waveform repaint is skipped unless a popup needs it */
void __wrap___DrawWindow(u8 *vram)
{
    if (mode && pre[mode - 1].kind == K_XY && !(PopType & (BLOCKING | DEMO_POP)))
        return;
    __real___DrawWindow(vram);
}
#endif

void __wrap_Keys_Detect(void)
{
    static u16 prev;

    __real_Keys_Detect();
    stack_paint();
    prod_idle();
    if (About_Flag) {            /* About screen owns the display */
        prev = KeyIn;
        return;
    }
    if (KeyIn == K_PWR && prev != K_PWR && !(PopType & PWR_POP) && !StdBy_Flag) {
        u8 was = want(mode);

        mode = (mode + 1) % (NPRE + 1);
        if (want(mode) != was)
            set_depth(want(mode));
        xy_dirty = 1;
        latch = 0;
        clear();
        if (mode)
            label();
        v0 = 0;
        v1 = DEPTH[PopMenu1_Value[WIN_Depth]];
        shown = 0;
        age = HOLD_MS;
        redo = 1;
        Beep(50);
        KeyIn = 0;               /* 1.37 would take this press as standby */
    }
    if (mode && pre[mode - 1].kind == K_XY && KeyIn && KeyIn != prev) {
        static const u8 code[] = { K_UP, K_UP, K_DOWN, K_DOWN, K_LEFT, K_RIGHT, K_LEFT, K_RIGHT };
        static u8 pos;

        pos = KeyIn == code[pos] ? pos + 1 : KeyIn == code[0];
        if (pos == sizeof code) {
            pos = 0;
            xy_egg = 1;
            egg_ms = 0;
            egg_t = SysCnt;
            xy_dirty = 1;
        }
    }
    prev = KeyIn;
    if (!mode) {
        if (shown && !(PopType & (BLOCKING | DEMO_POP)))
            ParamTab[POPF] = P_HID;
        shown = 0;
        return;
    }
    if (pre[mode - 1].kind == K_XY) {   /* the plot owns the wave window */
        if (shown) {
            ParamTab[POPF] = P_HID;
            shown = 0;
        }
        if (PopType & (BLOCKING | DEMO_POP))
            xy_dirty = 1;
        else if (xy_dirty)
            redo = 1;
    }
    if ((Status != STOP || redo) && poll())
        redo = 0;                /* a frozen capture is decoded once per mode */
    if (pre[mode - 1].kind == K_XY)
        return;
    if (direct()) {
        show();      /* no free popup layer: draw direct, every pass */
    } else if (PopType & BLOCKING) {
        shown = 0;
    } else if (!shown) {
        render(DEPTH[PopMenu1_Value[WIN_Depth]]);
    }
}

#ifdef FAULT_SHOW
/* Vectors point here (scripts/prepare.py). Show the stacked PC and LR plus CFSR and BFAR, then stop */
static void hex32(u8 *d, u32 v)
{
    u8 i;

    for (i = 0; i < 8; i++)
        d[i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 15];
}

void fault_c(const u32 *f, u32 kind)
{
    static const char tag[] = "HF MM BF UF ";
    u8 a[32] = "xx pc ........ lr ........", b[32] = "cfsr ........ bfar ........";
    u8 c[40] = "p";
    u8 j = 1;
    u8 i;

    for (i = 0; i < 2; i++)
        a[i] = tag[kind * 3 + i];
    hex32(a + 6, f[6]);
    hex32(a + 18, f[5]);
    a[26] = 0;
    hex32(b + 5, *(volatile u32 *)0xE000ED28);
    hex32(b + 19, *(volatile u32 *)0xE000ED38);
    b[27] = 0;
    /* popup state: flag, x, width, y*2, height*2, then PopType */
    for (i = 0; i < 5; i++) {
        hex32(c + j, (u32)ParamTab[POPF + i] << 16);
        j += 4;
        c[j++] = ' ';
    }
    hex32(c + j, (u32)PopType << 24);
    c[j + 2] = 0;
    SetColor(BLK, YEL);
    DispStr6x8(4, 210, PRN, c);
    DispStr6x8(4, 230, PRN, a);
    DispStr6x8(4, 220, PRN, b);
    for (;;)
        ;
}

#define FAULT_ENTRY(name, k) \
    __attribute__((naked)) void dso_##name(void) \
    { __asm volatile("tst lr, #4\n ite eq\n mrseq r0, msp\n mrsne r0, psp\n" \
                     "movs r1, #" #k "\n b fault_c"); }
FAULT_ENTRY(HardFault_Handler, 0)
FAULT_ENTRY(MemManage_Handler, 1)
FAULT_ENTRY(BusFault_Handler, 2)
FAULT_ENTRY(UsageFault_Handler, 3)
#endif

#ifdef QUIET_KEYS
/* 50 ms is the key click. Boot, power-off and volume beeps stay. */
extern void __real_Beep(u16 mS);
void __wrap_Beep(u16 mS)
{
    if (mS != 50)
        __real_Beep(mS);
}
#endif
