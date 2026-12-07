/* 512 point fixed point FFT for 12 bit samples. No static RAM:
   the caller provides re[512] and im[512] (int16_t). */
#ifndef FFT_H
#define FFT_H
#include <stdint.h>

#define FFT_N 512

/* Reads FFT_N samples from s, removes the mean, applies a Hann window and
   transforms. Afterwards mag[k] (k < FFT_N/2) is written to re[k].
   Magnitudes are in sample counts, about a quarter of a sine's peak
   amplitude (Hann window and the 1/N scaling). */
void fft_spectrum(const uint16_t *s, int16_t *re, int16_t *im);

/* Frequency of the strongest peaks, in 0.01 Hz, for sample rate fs (Hz).
   Peaks must reach 1/8 of the largest. Returns the number found (<= max). */
uint8_t fft_peaks(const int16_t *mag, uint32_t fs, uint32_t *f100, uint8_t max);
#endif
