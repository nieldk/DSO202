#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "fft.h"
static uint16_t s[FFT_N];
static int16_t re[FFT_N], im[FFT_N];
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void tone(double bins, double amp, double dc, double bins2, double amp2)
{
    for (int i = 0; i < FFT_N; i++)
        s[i] = (uint16_t)lround(dc + amp * sin(2 * M_PI * bins * i / FFT_N) +
                                amp2 * sin(2 * M_PI * bins2 * i / FFT_N));
}

int main(void)
{
    uint32_t f[4];
    uint8_t n;
    const uint32_t fs = 500000;      /* 976.5625 Hz per bin */

    /* single tone on and between bins, with a DC offset */
    double cases[] = { 20.0, 20.5, 33.3, 100.25, 7.0 };
    for (int c = 0; c < 5; c++) {
        tone(cases[c], 1000, 2048, 1, 0);
        fft_spectrum(s, re, im);
        n = fft_peaks(re, fs, f, 4);
        double want = cases[c] * fs / FFT_N * 100;
        CHECK(n >= 1);
        if (n >= 1) {
            double err = fabs((double)f[0] - want) / (fs / (double)FFT_N * 100);
            printf("bins %.2f -> %.1f Hz, error %.3f bin\n", cases[c], f[0] / 100.0, err);
            CHECK(err < 0.1);
        }
    }
    /* amplitude: the input is scaled up to fill 15 bit, so a tone reads about 4 times its swing / 4 * 2^shift */
    tone(40, 1000, 2048, 1, 0);
    fft_spectrum(s, re, im);
    printf("mag at bin 40: %d\n", re[40]);
    CHECK(re[40] > 3500 && re[40] < 4500);
    /* small swing (+-42 counts, as a 1 V/div sine on a DS202): one clean peak, no low bin spurs */
    for (int c = 0; c < 4; c++) {
        double b = 10.24 + c * 0.17;
        tone(b, 42, 2048, 1, 0);
        fft_spectrum(s, re, im);
        n = fft_peaks(re, 25000, f, 4);
        double err = fabs((double)f[0] - b * 25000 / FFT_N * 100) / (25000 / (double)FFT_N * 100);
        printf("small swing bins %.2f: %u peaks, error %.3f bin\n", b, n, err);
        CHECK(n == 1 && err < 0.1);
    }
    /* two tones, strongest first */
    tone(30, 1200, 2048, 80, 600);      /* stays inside 0..4095 */
    fft_spectrum(s, re, im);
    n = fft_peaks(re, fs, f, 4);
    CHECK(n == 2);
    if (n == 2) {
        CHECK(abs((int)f[0] - (int)(30 * fs / FFT_N * 100)) < 10000);
        CHECK(abs((int)f[1] - (int)(80 * fs / FFT_N * 100)) < 10000);
    }
    /* flat input has no peaks */
    for (int i = 0; i < FFT_N; i++) s[i] = 2048;
    fft_spectrum(s, re, im);
    CHECK(fft_peaks(re, fs, f, 4) == 0);
    /* full range 12 bit noise and full scale square wave must not overflow */
    srand(1);
    for (int i = 0; i < FFT_N; i++) s[i] = rand() % 4096;
    fft_spectrum(s, re, im);
    for (int i = 0; i < FFT_N; i++) s[i] = (i / 16) & 1 ? 4095 : 0;
    fft_spectrum(s, re, im);
    n = fft_peaks(re, fs, f, 4);
    CHECK(n >= 1 && abs((int)f[0] - (int)(16 * fs / FFT_N * 100)) < 10000);
    printf(fails ? "FAILED %d\n" : "ok\n", fails);
    return fails != 0;
}
