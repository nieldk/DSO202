#include "decode.h"

static uint8_t par(uint16_t v)
{
    v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1;
    return v & 1;
}

/* Bit time in 1/16 samples. The shortest run gives a first guess; then every
   run of 1..9 bits is divided by the current guess and the guess is refit, so
   a fractional samples-per-bit does not drift over a frame. */
uint16_t dec_autobit(const uint16_t *s, uint16_t n, uint16_t thr)
{
    uint16_t i, run, min = 0;
    uint32_t spb, sum, bits, nb;
    uint8_t first, pass;

    for (pass = 0; pass < 4; pass++) {
        first = 1;
        run = 1;
        sum = bits = 0;
        for (i = 1; i < n; i++) {
            if ((s[i] > thr) == (s[i - 1] > thr)) {
                run++;
                continue;
            }
            if (!first && run >= 2) {
                if (!pass) {
                    if (!min || run < min)
                        min = run;
                } else if (run * 16UL <= spb * 19 / 2) {
                    nb = (run * 16UL + spb / 2) / spb;
                    sum += run;
                    bits += nb ? nb : 1;
                }
            }
            first = 0;
            run = 1;
        }
        if (!pass) {
            if (!min)
                return 0;
            spb = min * 16UL;
        } else if (bits) {
            spb = (sum * 16 + bits / 2) / bits;
        }
    }
    return spb;
}

/* A capture that starts inside a frame misframes the bits before the first
   real idle. Start at the first idle of at least `bits` bit times, but only
   if it begins within DEC_LEAD_FRAMES frames; otherwise keep the whole buffer. */
#ifndef DEC_LEAD_FRAMES
#define DEC_LEAD_FRAMES 3   /* 0 turns the rule off */
#endif
static uint16_t lead_skip(const uint16_t *s, uint16_t n, uint16_t thr,
                          uint8_t inv, uint16_t spb16, uint8_t bits)
{
    uint32_t need = (uint32_t)spb16 * bits / 16;
    uint32_t lim = need * DEC_LEAD_FRAMES;
    uint32_t i, st = 0;
    uint8_t idle;

    for (i = 0; i < n && i <= lim + need; i++) {
        idle = (s[i] > thr) ^ inv;
        if (!idle) {
            st = i + 1;
            continue;
        }
        if (i + 1 - st >= need)
            return st + 1 < n ? st + 1 : 1;
    }
    return 1;
}

uint16_t dec_uart(const uint16_t *s, uint16_t n, uint16_t thr, uint8_t inv,
                  uint16_t spb16, uint8_t nbits, uint8_t parity,
                  dec_item_t *out, uint16_t max)
{
    uint16_t i = 1, cnt = 0;
    uint8_t extra = parity ? 1 : 0;
    uint32_t span = (uint32_t)spb16 * (nbits + extra + 2) / 16;

    if (!spb16 || nbits < 5 || nbits > 9)
        return 0;
    i = lead_skip(s, n, thr, inv, spb16, nbits + extra + 1);
    while (i < n && cnt < max) {
        uint8_t prev = (s[i - 1] > thr) ^ inv, cur = (s[i] > thr) ^ inv;
        uint16_t b, w = 0;
        uint8_t k, f = 0, ones = 0;

        if (!(prev && !cur) || i + span >= n) {
            if (i + span >= n)
                break;
            i++;
            continue;
        }
        {   /* glitch filter: the line must have idled for 0.6 bit before the start */
            uint16_t w = (uint32_t)spb16 * 3 / 80, j;

            if (w > i)
                w = i;
            for (j = 1; j <= w; j++)
                if (!((s[i - j] > thr) ^ inv))
                    break;
            if (j <= w || w < 2) {
                i++;
                continue;
            }
        }
        /* bit k is sampled at start + (k + 1.5) bit times */
        for (k = 0; k < nbits + extra; k++) {
            uint32_t p = i + ((uint32_t)spb16 * (2 * k + 3)) / 32;
            b = (s[p] > thr) ^ inv;
            if (k < nbits)
                w |= b << k;
            else if (b != (par(w) ^ (parity == 1)))
                f |= DEC_PE;
            ones += b;
        }
        {
            uint32_t p = i + ((uint32_t)spb16 * (2 * (nbits + extra) + 3)) / 32;
            if (!((s[p] > thr) ^ inv))
                f |= DEC_FE;
        }
        (void)ones;
        if (f & DEC_FE) {
            i++;          /* bad stop: resync on the next edge */
            continue;
        }
        out[cnt].pos = i;
        out[cnt].data = w;
        out[cnt].flags = f;
        cnt++;
        i += span - spb16 / 32;   /* land inside the stop bit */
    }
    return cnt;
}

uint16_t dec_i2c(const uint16_t *scl, const uint16_t *sda, uint16_t n,
                 uint16_t thr_scl, uint16_t thr_sda,
                 dec_item_t *out, uint16_t max)
{
    uint16_t i, cnt = 0, start = 0, w = 0;
    uint8_t k = 0, first = 0, inb = 0;

    for (i = 1; i < n && cnt < max; i++) {
        uint8_t c0 = scl[i - 1] > thr_scl, c1 = scl[i] > thr_scl;
        uint8_t d0 = sda[i - 1] > thr_sda, d1 = sda[i] > thr_sda;

        if (c1 && d0 && !d1) {                 /* start */
            out[cnt].pos = i; out[cnt].data = 0; out[cnt].flags = I2C_START;
            cnt++; k = 0; w = 0; first = 1; inb = 1;
        } else if (c1 && !d0 && d1) {          /* stop */
            out[cnt].pos = i; out[cnt].data = 0; out[cnt].flags = I2C_STOP;
            cnt++; inb = 0;
        } else if (inb && !c0 && c1) {         /* scl rising: sample sda */
            if (k == 0)
                start = i;
            if (k < 8) {
                w = (w << 1) | d1;
                k++;
            } else {                           /* 9th bit is the ack */
                out[cnt].pos = start;
                out[cnt].data = w;
                out[cnt].flags = (d1 ? I2C_NACK : 0) | (first ? I2C_ADDR : 0);
                cnt++; k = 0; w = 0; first = 0;
            }
        }
    }
    return cnt;
}

uint16_t dec_spi(const uint16_t *clk, const uint16_t *dat, uint16_t n,
                 uint16_t thr_clk, uint16_t thr_dat, uint8_t cpol, uint8_t cpha, uint8_t msb_first,
                 uint8_t nbits, uint16_t gap, dec_item_t *out, uint16_t max)
{
    uint16_t i, cnt = 0, w = 0, start = 0, idle = 0;
    uint8_t k = 0;

    if (nbits < 1 || nbits > 16)
        return 0;
    for (i = 1; i < n && cnt < max; i++) {
        uint8_t c0 = clk[i - 1] > thr_clk, c1 = clk[i] > thr_clk;
        uint8_t lead = c0 != c1 && (c1 != cpol);   /* leading edge */
        uint8_t trail = c0 != c1 && !lead;

        idle++;
        if (!(lead || trail))
            continue;
        if (gap && idle > gap)
            k = 0;
        idle = 0;
        if (cpha ? trail : lead) {
            uint8_t b = dat[i] > thr_dat;
            if (k == 0) { start = i; w = 0; }
            w = msb_first ? (w << 1) | b : w | ((uint16_t)b << k);
            if (++k == nbits) {
                out[cnt].pos = start; out[cnt].data = w; out[cnt].flags = 0;
                cnt++; k = 0;
            }
        }
    }
    return cnt;
}
