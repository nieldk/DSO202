#include "fft.h"
#include "fft_tab.h"

static int16_t sn(uint16_t k)           /* sin(2*pi*k/512) */
{
    k &= 511;
    return k < 256 ? sintab[k] : -sintab[k - 256];
}

static int16_t cs(uint16_t k)
{
    return sn(k + 128);
}

static uint16_t isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1UL << 30;

    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

void fft_spectrum(const uint16_t *s, int16_t *re, int16_t *im)
{
    uint16_t i, j, m, k, len;
    int32_t sum = 0, mean, peak = 0;
    uint8_t sh = 0;

    for (i = 0; i < FFT_N; i++)
        sum += s[i];
    mean = sum / FFT_N;
    for (i = 0; i < FFT_N; i++) {              /* gain so the swing fills 15 bit */
        int32_t d = s[i] - mean;

        if (d < 0)
            d = -d;
        if (d > peak)
            peak = d;
    }
    while (peak && (peak << (sh + 1)) < 16384)
        sh++;
    for (i = 0; i < FFT_N; i++) {
        int32_t w = (32768 - cs(i)) / 2;           /* Hann, Q15 */
        re[i] = (((int32_t)(s[i] - mean) * (1L << sh)) * w) >> 15;
        im[i] = 0;
    }
    /* bit reversal */
    for (i = 1, j = 0; i < FFT_N; i++) {
        uint16_t bit = FFT_N >> 1;
        int16_t t;

        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            t = re[i]; re[i] = re[j]; re[j] = t;
        }
    }
    /* radix 2, halve every stage so 16 bit values cannot overflow */
    for (len = 2; len <= FFT_N; len <<= 1) {
        uint16_t step = FFT_N / len;

        for (m = 0; m < FFT_N; m += len) {
            for (k = 0; k < len / 2; k++) {
                int32_t wr = cs(k * step), wi = -sn(k * step);
                int16_t *ar = &re[m + k], *ai = &im[m + k];
                int16_t *br = &re[m + k + len / 2], *bi = &im[m + k + len / 2];
                int32_t tr = (wr * *br - wi * *bi) >> 15;
                int32_t ti = (wr * *bi + wi * *br) >> 15;

                *br = (*ar - tr + 1) >> 1;
                *bi = (*ai - ti + 1) >> 1;
                *ar = (*ar + tr + 1) >> 1;
                *ai = (*ai + ti + 1) >> 1;
            }
        }
    }
    for (k = 0; k < FFT_N / 2; k++) {
        int32_t a = re[k], b = im[k];

        re[k] = isqrt(a * a + b * b);
    }
}

uint8_t fft_peaks(const int16_t *mag, uint32_t fs, uint32_t *f100, uint8_t max)
{
    uint8_t n = 0;
    int16_t top = 0;
    uint16_t k;
    uint32_t fb = fs * 100 / FFT_N;
    for (k = 1; k < FFT_N / 2 - 1; k++)
        if (mag[k] > top)
            top = mag[k];
    if (top < 4)
        return 0;
    {
        uint16_t used[8];

        while (n < max && n < 8) {
            uint16_t best = 0;
            int16_t bm = 0;

            for (k = 1; k < FFT_N / 2 - 1; k++) {
                uint8_t skip = 0, u;

                for (u = 0; u < n; u++)
                    if (k + 3 > used[u] && k < used[u] + 3)
                        skip = 1;
                if (!skip && mag[k] > bm && mag[k] >= mag[k - 1] &&
                    mag[k] >= mag[k + 1]) {
                    bm = mag[k];
                    best = k;
                }
            }
            if (!best || bm < top / 8)
                break;
            used[n] = best;
            {
                int32_t l = mag[best - 1], c = mag[best], r = mag[best + 1];
                int32_t d16 = 0, nb = r >= l ? r : l;

                /* Hann: neighbour/peak = (1 + d) / (2 - d), d = offset in bins */
                if (c > 0 && 2 * nb > c)
                    d16 = (16 * (2 * nb - c)) / (c + nb);      /* 0..8 = 0..0.5 bin */
                if (r < l)
                    d16 = -d16;
                f100[n] = (uint32_t)((int32_t)(fb * best) + (int32_t)fb * d16 / 16);
            }
            n++;
        }
    }
    return n;
}
