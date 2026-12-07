#include <stdio.h>
#include <string.h>
#include <math.h>
#include "stock.h"
#define N 4000
s32 PmaxA, PminA, PmaxB, PminB, PvppA, PvppB;
s16 PopMenu1_Value[4];
uc16 PSC[] = { 2, 2, 2, 2, 4, 32 };
uc16 ARR[] = { 29, 29, 29, 29, 29, 9 };
const uint16_t DEPTH[] = { N, N, N, 8192 };
u8 PopType; u16 KeyIn;
static struct dma d; struct dma *DMA_CH_A = &d;
uint16_t Smpl[2 * 8192];
void SetColor(u16 b, u16 f) { (void)b; (void)f; }
void Beep(u16 ms) { (void)ms; }
volatile u32 SysCnt;
u8 Status;
void Update_Status(void) {}
void __real_ADC_Start(void) {}
void __real_Keys_Detect(void) {}
static char L205[64], L195[64];
void DispStr6x8(u16 x, u16 y, u8 m, u8 *s) { (void)m; (void)x; strcpy(y == 205 ? L205 : L195, (char *)s); }
void __wrap_Keys_Detect(void);
void __wrap_ADC_Start(void);

static void stats(void)
{
    PmaxA = PmaxB = 3000; PminA = PminB = 1000; PvppA = PvppB = 2000;
}
static int cur;
static void wait_hold(void) { int i; for (i = 0; i < 3; i++) { SysCnt = (SysCnt + 900) % 1000; KeyIn = 0; __wrap_Keys_Detect(); } }
static void press(void) { KeyIn = 0; __wrap_Keys_Detect(); KeyIn = K_PWR; __wrap_Keys_Detect(); cur = (cur + 1) % 12; }

static void mode_force(int n)
{
    while (cur != n) press();
    if (n == 0) return;
    wait_hold();
}
static int fails;
static void expect(const char *what, const char *want)
{
    if (strncmp(L205, want, strlen(want))) {
        printf("FAIL %s: want |%s| got |%s|\n", what, want, L205);
        fails++;
    } else
        printf("ok   %-10s |%.30s|\n", what, L205);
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
    for (int i = 0; i < 3; i++) { SysCnt = (SysCnt + 900) % 1000; __wrap_ADC_Start(); }
    if (Status != 2) { printf("FAIL stop on data\n"); fails++; }
    for (int i = 0; i < 512; i++)
        Smpl[i] = 2048 + (int)(1000 * sin(2 * M_PI * 20 * i / 512.0));
    mode_force(11); expect("FFT", "FFT 512 19.53k");
    for (int i = 0; i < 512; i++)
        Smpl[i] = 2048 + (int)(1000 * sin(2 * M_PI * 20 * i / 512.0) + 400 * sin(2 * M_PI * 150 * i / 512.0));
    mode_force(11); wait_hold(); expect("FFT 2 tones", "FFT 512 19.53k 146.48k");
    PopMenu1_Value[WIN_Depth] = 3; mode_force(11); wait_hold(); expect("FFT 8K", "FFT 512 -");
    PopMenu1_Value[WIN_Depth] = 0;
    PopMenu1_Value[TIM_Base] = 2; wait_hold(); expect("FFT rate", "FFT 512 -");
    PopMenu1_Value[TIM_Base] = 5;
    for (int i = 0; i < N; i++) Smpl[i] = Smpl[8192 + i] = 2000;
    PvppA = PvppB = 10; mode_force(1); expect("no signal", "UART 8N1 -");
    mode_force(0);
    printf(fails ? "FAILED %d\n" : "all ok\n", fails);
    return fails != 0;
}
