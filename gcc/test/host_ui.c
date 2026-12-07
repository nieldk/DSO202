#include <stdio.h>
#include <string.h>
#include "stock.h"
#define N 4000
s32 PmaxA, PminA, PmaxB, PminB, PvppA, PvppB;
s16 PopMenu1_Value[4];
const uint16_t DEPTH[] = { N };
u8 PopType; u16 KeyIn;
static struct dma d; struct dma *DMA_CH_A = &d;
uint16_t Smpl[2 * 8192];
void SetColor(u16 b, u16 f) { (void)b; (void)f; }
void Beep(u16 ms) { (void)ms; }
void __real_Keys_Detect(void) {}
void DispStr6x8(u16 x, u16 y, u8 m, u8 *s) { (void)m; printf("y=%u x=%u |%s|\n", y, x, s); }
void __wrap_Keys_Detect(void);

static void stats(void)
{
    PmaxA = PmaxB = 3000; PminA = PminB = 1000; PvppA = PvppB = 2000;
}
static void press(void) { KeyIn = 0; __wrap_Keys_Detect(); KeyIn = K_PWR; __wrap_Keys_Detect(); }

int main(void)
{
    int p = 40, i, k;
    const char *msg = "Hi!";
    uint16_t *a = Smpl, *b = Smpl + 8192;

    stats();
    /* UART 9600-like, 12 samples per bit, 8N1 */
    for (i = 0; i < N; i++) a[i] = 3000;
    for (const char *c = msg; *c; c++) {
        for (k = 0; k < 12; k++) a[p++] = 1000;
        for (int bit = 0; bit < 8; bit++)
            for (k = 0; k < 12; k++) a[p++] = ((*c >> bit) & 1) ? 3000 : 1000;
        for (k = 0; k < 24; k++) a[p++] = 3000;
    }
    puts("mode 1 (UART)"); press();
    /* I2C: S 50W 3C P-ish: addr 0xA0 ack, 0x3C ack */
    for (i = 0; i < N; i++) a[i] = b[i] = 3000;
    {
        int bits[18], nb = 0; uint8_t by[2] = { 0xA0, 0x3C };
        p = 10;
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
    puts("mode 2 (I2C)"); press();
    /* SPI mode 0 msb: 0x9C 0x3A */
    for (i = 0; i < N; i++) { a[i] = 1000; b[i] = 1000; }
    {
        uint8_t w[2] = { 0x9C, 0x3A }; p = 10;
        for (i = 0; i < 2; i++)
            for (k = 7; k >= 0; k--) {
                int v = ((w[i] >> k) & 1) ? 3000 : 1000;
                for (int j = 0; j < 6; j++) { b[p + j] = v; a[p + j] = j >= 3 ? 3000 : 1000; }
                p += 6;
            }
    }
    puts("mode 3 (SPI)"); press();
    /* flat line must show a dash, not garbage */
    for (i = 0; i < N; i++) a[i] = b[i] = 2000;
    PvppA = PvppB = 10;
    puts("mode 1, no signal"); press(); press(); press();
    return 0;
}
