#include "decode.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "stock.h"
#define N 4000
s32 PmaxA, PminA, PmaxB, PminB, PvppA, PvppB;
s16 PopMenu1_Value[8];
uc16 PSC[20] = { 2, 2, 2, 2, 4, 32, 32, 32, 32, 32, 32, 64, 128, 128, 256, 512, 512, 512, 1024, 1024 };
uc16 ARR[20] = { 29, 29, 29, 29, 29, 9, 18, 36, 90, 180, 360, 450, 450, 900, 1125, 1125, 2250, 5625, 5625, 11250 };
const uint16_t DEPTH[] = { N, N, N, 8192 };
u8 PopType; u16 KeyIn; u8 StdBy_Flag; u8 About_Flag;
void prod_idle(void) {}
u8 xy_egg;
static int xy_calls, xy_redraws, dw_calls;
void xy_plot(u16 n, u8 r) { (void)n; xy_calls++; xy_redraws += r; }
void __real___DrawWindow(u8 *v) { (void)v; dw_calls++; }
extern void __wrap___DrawWindow(u8 *v);
void smooth_capture(void) {}
void smooth_reset(void) {}
void stack_paint(void) {}
static struct dma d; struct dma *DMA_CH_A = &d;
uint16_t Smpl[2 * 8192];
void SetColor(u16 b, u16 f) { (void)b; (void)f; }
void Beep(u16 ms) { (void)ms; }
volatile u32 SysCnt;
u8 Status;
void Update_Status(void) {}
static int adc_starts;
void __real_ADC_Start(void) { adc_starts++; }
void __real_Keys_Detect(void) {}
void __real_Process(void) {}
static char LH[64], L205[64], L195[64];
static char CMP[128];
void DispStr6x8(u16 x, u16 y, u8 m, u8 *s)
{
    (void)m; (void)x;
    strcpy(y == 215 ? LH : y == 205 ? L205 : L195, (char *)s);
}
/* popup stand-ins */
u16 pt[16]; u16 *ParamTab = pt;
static char PR[64][64]; static int opens, pix;
void PopColor(u16 b, u16 f) { (void)b; (void)f; }
void OpenPop(u8 x, u8 y, u8 h, u8 w, u8 m)
{
    (void)x; (void)y; (void)h; (void)w; (void)m;
    opens++; pix = 0;
    for (int i = 0; i < 64; i++) PR[i][0] = 0;
}
void Pop_STR6x8(u16 x, u16 y, u8 m, u8 *s)
{
    (void)x; (void)m;
    if (*s && y < 64) strcpy(PR[y], (char *)s);
}
void PopPixel(u8 c) { (void)c; pix++; }
void __wrap_Keys_Detect(void);
void __wrap_ADC_Start(void);
void dec_proc(unsigned char on);
void guard_pop(void);

static void stats(void)
{
    PmaxA = PmaxB = 3000; PminA = PminB = 1000; PvppA = PvppB = 2000;
}
static int cur;
static void wait_hold(void) { int i; for (i = 0; i < 3; i++) { SysCnt = (SysCnt + 900) % 1000; KeyIn = 0; __wrap_Keys_Detect(); } }
static int keep_depth;   /* the auto depth switch is only under test in one block */
static void press(void) { KeyIn = 0; __wrap_Keys_Detect(); KeyIn = K_PWR; __wrap_Keys_Detect(); cur = (cur + 1) % 13; if (!keep_depth) PopMenu1_Value[WIN_Depth] = 0; }

static void mode_force(int n)
{
    while (cur != n) press();
    if (n == 0) return;
    wait_hold();
}
static int fails;
static void trim(char *d, const char *s)
{
    size_t n = strlen(s);
    while (n && s[n - 1] == ' ') n--;
    memcpy(d, s, n);
    d[n] = 0;
}
static void expect(const char *what, const char *want)
{
    char h[64];
    trim(h, LH);
    snprintf(CMP, sizeof CMP, "%s %s", h, L205);
    if (strncmp(CMP, want, strlen(want))) {
        printf("FAIL %s: want |%s| got |%s|\n", what, want, CMP);
        fails++;
    } else
        printf("ok   %-10s |%.30s|\n", what, CMP);
}

static void uart_wave(int nbits, int parity, int spb)
{
    int p = 40, k, bit;
    for (int i = 0; i < N; i++) Smpl[i] = 3000;
    for (const char *c = "Hi!"; *c; c++) {
        int ones = 0;
        for (k = 0; k < spb; k++) Smpl[p++] = 1000;
        for (bit = 0; bit < nbits; bit++) {
            int v = (*c >> bit) & 1; ones += v;
            for (k = 0; k < spb; k++) Smpl[p++] = v ? 3000 : 1000;
        }
        if (parity) {
            int v = (parity == 1) ? !(ones & 1) : (ones & 1);
            for (k = 0; k < spb; k++) Smpl[p++] = v ? 3000 : 1000;
        }
        for (k = 0; k < 2 * spb; k++) Smpl[p++] = 3000;
    }
}

static void i2c_wave(void)
{
    uint16_t *a = Smpl, *b = Smpl + 8192;
    int bits[18], nb = 0, p = 10, i, k; uint8_t by[2] = { 0xA0, 0x3C };
    for (i = 0; i < N; i++) a[i] = b[i] = 3000;
    for (i = 0; i < 2; i++) { for (k = 7; k >= 0; k--) bits[nb++] = (by[i] >> k) & 1; bits[nb++] = 0; }
    b[p++] = 1000;
    for (i = 0; i < nb; i++) {
        int v = bits[i] ? 3000 : 1000;
        a[p] = 1000; b[p] = v; p++; a[p] = 1000; b[p] = v; p++;
        a[p] = 3000; b[p] = v; p++; a[p] = 3000; b[p] = v; p++;
        a[p] = 1000; b[p] = v; p++;
    }
    a[p] = 1000; b[p] = 1000; p++; a[p] = 3000; b[p] = 1000; p++; a[p] = 3000; b[p] = 3000; p++;
}

static void spi_wave(int cpol, int cpha, int nbits)
{
    uint16_t *a = Smpl, *b = Smpl + 8192;
    uint16_t w[2] = { nbits == 16 ? 0x9C3A : 0x9C, nbits == 16 ? 0xA55A : 0x3A };
    int p = 10;
    for (int i = 0; i < N; i++) { a[i] = cpol ? 3000 : 1000; b[i] = 1000; }
    for (int i = 0; i < 2; i++)
        for (int k = nbits - 1; k >= 0; k--) {
            int v = ((w[i] >> k) & 1) ? 3000 : 1000;
            for (int j = 0; j < 6; j++) {
                int hi = cpha ? (j < 3) : (j >= 3);
                b[p + j] = v;
                a[p + j] = (hi ^ cpol) ? 3000 : 1000;
            }
            p += 6;
        }
}

int main(void)
{
    stats();
    PopType = DEMO_POP;           /* direct-draw path, checked by expect() */
    PopMenu1_Value[TIM_Base] = 5;
    uart_wave(8, 0, 12); press(); expect("UART 8N1", "UART 8N1 41667 48 69 21");
    uart_wave(8, 2, 12); press(); expect("UART 8E1", "UART 8E1 41667 48 69 21");
    uart_wave(8, 1, 12); press(); expect("UART 8O1", "UART 8O1 41667 48 69 21");
    uart_wave(7, 2, 12); press(); expect("UART 7E1", "UART 7E1 41667 48 69 21");
    uart_wave(8, 1, 12); mode_force(2); expect("E1 on O1 data", "UART 8E1 41667 48*69*21*");
    uart_wave(8, 0, 52); mode_force(1); expect("9600 snap", "UART 8N1 9600 48 69 21");
    PopMenu1_Value[TIM_Base] = 2; mode_force(1); expect("no baud", "UART 8N1 48 69 21");
    PopMenu1_Value[TIM_Base] = 5;
    i2c_wave();      mode_force(5); expect("I2C", "I2C S A0W 3C P");
    spi_wave(0, 0, 8); mode_force(6); expect("SPI m0", "SPI m0 8 9C 3A");
    spi_wave(0, 1, 8); mode_force(7); expect("SPI m1", "SPI m1 8 9C 3A");
    spi_wave(1, 0, 8); mode_force(8); expect("SPI m2", "SPI m2 8 9C 3A");
    spi_wave(1, 1, 8); mode_force(9); expect("SPI m3", "SPI m3 8 9C 3A");
    spi_wave(0, 0, 16); mode_force(10); expect("SPI 16", "SPI m0 16 9C3A A55A");
    uart_wave(8, 0, 12); mode_force(1); Status = 0;
    for (int i = 0; i < 3; i++) { SysCnt = (SysCnt + 900) % 1000; dec_proc(1); __wrap_ADC_Start(); dec_proc(0); }
    if (Status != 2) { printf("FAIL stop on data\n"); fails++; }
    /* strong signal, no frames: the reason stays up, with the first run lengths */
    for (int i = 0; i < N; i++) Smpl[i] = (i % 13) < 4 ? 1000 : 3000;   /* every stop bit fails */
    stats(); mode_force(1); wait_hold(); Status = 0;
    SysCnt = (SysCnt + 100) % 1000; dec_proc(1); __wrap_ADC_Start(); dec_proc(0);
    KeyIn = 0; __wrap_Keys_Detect();
    if (strncmp(LH, "UART 8N1 - s", 12)) { printf("FAIL strong failure |%s|\n", LH); fails++; }
    /* later idle captures must not wipe the failure */
    PvppA = PvppB = 10; wait_hold();
    SysCnt = (SysCnt + 900) % 1000; dec_proc(1); __wrap_ADC_Start(); dec_proc(0);
    KeyIn = 0; __wrap_Keys_Detect();
    if (!strstr(LH, "v2000")) { printf("FAIL failure latched |%s|\n", LH); fails++; }
    /* menu code restarting the capture must not decode or draw */
    /* the PWR press is consumed, except while the screen is in standby */
    mode_force(0); KeyIn = 0; __wrap_Keys_Detect(); KeyIn = K_PWR; __wrap_Keys_Detect();
    if (KeyIn != 0) { printf("FAIL pwr press not consumed\n"); fails++; }
    cur = (cur + 1) % 13;
    StdBy_Flag = 1; KeyIn = 0; __wrap_Keys_Detect(); KeyIn = K_PWR; __wrap_Keys_Detect();
    if (KeyIn != K_PWR) { printf("FAIL standby wake press eaten\n"); fails++; }
    StdBy_Flag = 0; mode_force(0);
    /* depth follows FFT: 4K in, 8K out, untouched between decoders and while stopped */
    keep_depth = 1; Status = 0; mode_force(0);
    PopMenu1_Value[WIN_Depth] = 3; PopMenu1_Value[WIN_T0] = 2; adc_starts = 0;
    mode_force(11);
    if (PopMenu1_Value[WIN_Depth] != 2 || PopMenu1_Value[WIN_Posi] != DEPTH[2] - 305 || adc_starts != 1)
        { printf("FAIL depth into fft\n"); fails++; }
    mode_force(0);
    /* off is reached through XY: 4K to 2K to 8K */
    if (PopMenu1_Value[WIN_Depth] != 3 || adc_starts != 3) { printf("FAIL depth out of fft\n"); fails++; }
    adc_starts = 0; mode_force(1); mode_force(5);
    if (PopMenu1_Value[WIN_Depth] != 3 || adc_starts != 0) { printf("FAIL depth between decoders\n"); fails++; }
    mode_force(0); adc_starts = 0; Status = 2; mode_force(11);
    if (PopMenu1_Value[WIN_Depth] != 3 || adc_starts != 0) { printf("FAIL depth changed while stopped\n"); fails++; }
    Status = 0; mode_force(0);
    /* XY: 2K depth, the plot owns the wave window, popups get it back */
    u8 pt0 = PopType;
    PopType = 0; adc_starts = 0; PopMenu1_Value[WIN_Depth] = 3; xy_calls = xy_redraws = dw_calls = 0;
    mode_force(12);
    if (PopMenu1_Value[WIN_Depth] != 1 || adc_starts != 2) { printf("FAIL depth into xy %d %d\n", PopMenu1_Value[WIN_Depth], adc_starts); fails++; }
    if (!xy_calls || xy_redraws != 1) { printf("FAIL xy first frame %d %d\n", xy_calls, xy_redraws); fails++; }
    __wrap___DrawWindow(0);
    if (dw_calls) { printf("FAIL xy lets the stock window repaint\n"); fails++; }
    {   /* easter egg: U U D D L R L R in XY, stops after 10 s */
        static const u8 seq[] = { 0x08, 0x08, 0x10, 0x10, 0x20, 0x40, 0x20, 0x40 };
        int k;

        for (k = 0; k < 8; k++) {
            if (k == 7 && xy_egg) { printf("FAIL egg early\n"); fails++; }
            KeyIn = seq[k]; __wrap_Keys_Detect(); KeyIn = 0; __wrap_Keys_Detect();
        }
        if (!xy_egg) { printf("FAIL egg not started\n"); fails++; }
        for (k = 0; k < 12 && xy_egg; k++) { SysCnt = (SysCnt + 900) % 1000; KeyIn = 0; __wrap_Keys_Detect(); }
        if (xy_egg || k < 10) { printf("FAIL egg end %d\n", k); fails++; }
        KeyIn = 0x08; __wrap_Keys_Detect(); KeyIn = 0; __wrap_Keys_Detect();
        KeyIn = 0x10; __wrap_Keys_Detect(); KeyIn = 0; __wrap_Keys_Detect();
        if (xy_egg) { printf("FAIL egg wrong keys\n"); fails++; }
    }
    PopType = LIST_POP; KeyIn = 0; __wrap_Keys_Detect(); __wrap___DrawWindow(0);
    if (dw_calls != 1) { printf("FAIL popup over xy not drawn\n"); fails++; }
    PopType = 0; xy_redraws = 0; KeyIn = 0; __wrap_Keys_Detect();
    if (xy_redraws != 1) { printf("FAIL xy repaint after popup\n"); fails++; }
    xy_calls = 0; PopMenu1_Value[WIN_Depth] = 3; Status = 2; mode_force(0); mode_force(12);
    if (xy_calls) { printf("FAIL xy plots at depth > 2K\n"); fails++; }
    Status = 0; PopMenu1_Value[WIN_Depth] = 1; adc_starts = 0; mode_force(0);
    if (PopMenu1_Value[WIN_Depth] != 3 || adc_starts != 1) { printf("FAIL depth out of xy\n"); fails++; }
    dw_calls = 0; __wrap___DrawWindow(0);
    if (dw_calls != 1) { printf("FAIL window repaint after xy\n"); fails++; }
    PopType = pt0;
    PopMenu1_Value[WIN_Depth] = 0; PopMenu1_Value[WIN_T0] = 0; keep_depth = 0;
    Status = 0; stats(); uart_wave(8, 0, 12); mode_force(1);
    SysCnt = (SysCnt + 900) % 1000; __wrap_ADC_Start();
    if (Status == 2) { printf("FAIL decoded outside Process\n"); fails++; }
    Status = 0;
    for (int i = 0; i < 512; i++)
        Smpl[i] = 2048 + (int)(1000 * sin(2 * M_PI * 20 * i / 512.0));
    mode_force(11); expect("FFT", "FFT 512 19.53k");
    for (int i = 0; i < 512; i++)
        Smpl[i] = 2048 + (int)(1000 * sin(2 * M_PI * 20 * i / 512.0) + 400 * sin(2 * M_PI * 150 * i / 512.0));
    mode_force(11); wait_hold(); expect("FFT 2 tones", "FFT 512 19.53k 146.48k");
    PopMenu1_Value[WIN_Depth] = 3; mode_force(11); wait_hold(); expect("FFT 8K", "FFT 512 d>4K");
    PopMenu1_Value[WIN_Depth] = 0;
    PopMenu1_Value[TIM_Base] = 2; wait_hold(); expect("FFT rate", "FFT 512 t<10us");
    PopMenu1_Value[TIM_Base] = 12; wait_hold(); expect("FFT slow", "FFT 512 t>5ms");
    PopMenu1_Value[TIM_Base] = 5;
    { u16 v = PvppA; PvppA = 10; wait_hold(); expect("FFT low", "FFT 512 low"); PvppA = v; }
    for (int i = 0; i < N; i++) Smpl[i] = Smpl[8192 + i] = 2000;
    PvppA = PvppB = 10; mode_force(1); expect("no signal", "UART 8N1 -");
    mode_force(0);
    /* long low tail makes the majority idle level wrong */
    PopType = DEMO_POP; stats(); uart_wave(8, 0, 12);
    for (int i = 1200; i < N; i++) Smpl[i] = 1000;
    mode_force(1); wait_hold(); expect("wrong idle", "UART 8N1 41667 48 69 21");
    /* a burst between hold periods is still caught */
    mode_force(1); Status = 0;
    PvppA = 10;
    SysCnt = (SysCnt + 100) % 1000; dec_proc(1); __wrap_ADC_Start(); dec_proc(0);
    if (Status == 2) { printf("FAIL stop on noise\n"); fails++; }
    stats(); uart_wave(8, 0, 12);
    SysCnt = (SysCnt + 100) % 1000; dec_proc(1); __wrap_ADC_Start(); dec_proc(0);
    if (Status != 2) { printf("FAIL burst inside hold\n"); fails++; }
    /* popup path */
    Status = 0;
    stats();
    PopType = 0;
    PopMenu1_Value[TIM_Base] = 5;
    uart_wave(8, 0, 12); mode_force(1);
    wait_hold();
    /* a popup whose size would overrun the buffer is hidden before the draw */
    { u16 sv = pt[PHx2]; pt[PHx2] = 114; pt[POPF] = SHOW; guard_pop();
      if (pt[POPF] != P_HID) { printf("FAIL guard\n"); fails++; }
      pt[PHx2] = sv; pt[POPF] = SHOW; }
    if (!opens || pt[POPF] != SHOW || strncmp(PR[26], "UART 8N1 41667", 14) ||
        strncmp(PR[14], "48 69 21", 8) || strncmp(PR[2], " H", 2) || pix < 200) {
        printf("FAIL popup: head |%.20s| hex |%.12s| txt |%.6s| pix %d\n", PR[26], PR[14], PR[2], pix);
        fails++;
    } else
        printf("ok   popup      |%.14s|%.8s|%.4s| pix %d\n", PR[26], PR[14], PR[2], pix);
    mode_force(0);
    PopType = LIST_POP; opens = 0; mode_force(1); wait_hold();
    if (opens) { printf("FAIL popup drawn under a stock dialog\n"); fails++; }
    printf(fails ? "FAILED %d\n" : "all ok\n", fails);
    return fails != 0;
}
