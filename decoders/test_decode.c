#include <stdio.h>
#include <string.h>
#include "decode.h"
#define N 4000
static uint16_t a[N], b[N];
static int fails, lead = 40;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void uart_wave(const uint8_t *msg, int len, int spb, int parity, int inv)
{
    int p = lead, i, k;
    for (int z = 0; z < N; z++) a[z] = inv ? 20 : 200;
    for (i = 0; i < len; i++) {
        int ones = 0;
        for (k = 0; k < spb; k++) a[p++] = inv ? 200 : 20;  /* start */
        for (k = 0; k < 8; k++) {
            int bit = (msg[i] >> k) & 1;
            ones += bit;
            for (int j = 0; j < spb; j++) a[p++] = (bit ^ inv) ? 200 : 20;
        }
        if (parity) {
            int bit = (parity == 1) ? !(ones & 1) : (ones & 1);
            for (int j = 0; j < spb; j++) a[p++] = (bit ^ inv) ? 200 : 20;
        }
        for (k = 0; k < spb * 2; k++) a[p++] = inv ? 20 : 200;
    }
}

int main(void)
{
    dec_item_t o[32];
    const uint8_t m[] = "Hi!\x55\x00\xff";
    int n, i;

    for (int inv = 0; inv < 2; inv++)
        for (int par = 0; par < 3; par++)
            for (int spb = 8; spb <= 33; spb += 5) {
                uart_wave(m, 6, spb, par, inv);
                n = dec_uart(a, N, 100, inv, spb * 16, 8, par, o, 32);
                CHECK(n == 6);
                CHECK(dec_autobit(a, N, 100) == spb * 16);
                for (i = 0; i < n && i < 6; i++) {
                    CHECK(o[i].data == m[i]);
                    CHECK(o[i].flags == 0);
                }
            }
    /* leading idle shorter than a bit must not set the bit time */
    uart_wave(m, 3, 52, 0, 0);
    CHECK(dec_autobit(a, N, 100) == 52 * 16);
    /* wrong parity flagged */
    lead = 140;
    uart_wave(m, 1, 10, 1, 0);
    lead = 40;
    n = dec_uart(a, N, 100, 0, 160, 8, 2, o, 32);
    CHECK(n == 1 && (o[0].flags & DEC_PE));

    /* frames written bit by bit: lead-in bits, then bytes with `gap` idle bits after each */
    {
        static const char lead[] = "0101010101" "0101011111" "00000";  /* 55 F5, then 5 idle */
        const char *msg = "LA104UART";
        int spb = 13, p = 0, k, j, t;

        /* capture starts at a frame boundary of junk: 55 F5 then a short idle */
        for (t = 0; t < 4; t++) {
            for (int z = 0; z < N; z++) a[z] = 200;
            p = 0;
            if (t == 0) {              /* junk, 5 idle bits, text: junk must go */
                for (k = 0; lead[k]; k++) {
                    int hi = lead[k] == '1' || (k >= 20);
                    for (j = 0; j < spb; j++) a[p++] = hi ? 200 : 20;
                }
            } else if (t == 1) {       /* starts at idle: unchanged */
                p = 60;
            } else if (t == 2) {       /* 6 back-to-back frames, no idle: keep all */
                for (int f = 0; f < 6; f++) {
                    for (j = 0; j < spb; j++) a[p++] = 20;
                    for (k = 0; k < 8; k++)
                        for (j = 0; j < spb; j++) a[p++] = (0x55 >> k) & 1 ? 200 : 20;
                    for (j = 0; j < spb; j++) a[p++] = 200;
                }
            } else {                   /* starts mid frame: three zero bits, then idle */
                for (j = 0; j < spb * 3; j++) a[p++] = 20;
                for (j = 0; j < spb * 3; j++) a[p++] = 200;
                for (k = 0; k < 6; k++) {   /* alternating tail */
                    for (j = 0; j < spb; j++) a[p++] = (k & 1) ? 200 : 20;
                }
                for (j = 0; j < spb * 12; j++) a[p++] = 200;
            }
            if (t != 2)
                for (j = 0; j < spb * 4; j++) a[p++] = 200;
            for (int c = 0; c < 9; c++) {
                for (j = 0; j < spb; j++) a[p++] = 20;
                for (k = 0; k < 8; k++)
                    for (j = 0; j < spb; j++) a[p++] = (msg[c] >> k) & 1 ? 200 : 20;
                for (j = 0; j < spb * 2; j++) a[p++] = 200;
            }
            n = dec_uart(a, N, 100, 0, spb * 16, 8, 0, o, 32);
            if (t == 2) {
                CHECK(n >= 6 && o[0].data == 0x55);   /* no idle in the lead: all frames kept */
            } else {
                CHECK(n == 9);
                for (i = 0; i < n && i < 9; i++)
                    CHECK(o[i].data == (uint8_t)msg[i]);
            }
        }
    }

    /* i2c: start, 0x50 W, ack, 0xA5, ack, stop */
    {
        int p = 10, k, bits[40], nb = 0;
        uint8_t bytes[2] = { 0xA0, 0xA5 };
        for (int z = 0; z < N; z++) a[z] = b[z] = 1;
        for (i = 0; i < 2; i++) {
            for (k = 7; k >= 0; k--) bits[nb++] = (bytes[i] >> k) & 1;
            bits[nb++] = 0;  /* ack */
        }
        a[p] = 1; b[p] = 1; p++;
        b[p++] = 0;          /* sda falls while scl high */
        for (i = 0; i < nb; i++) {
            a[p] = 0; b[p] = bits[i]; p++;
            a[p] = 0; b[p] = bits[i]; p++;
            a[p] = 1; b[p] = bits[i]; p++;
            a[p] = 1; b[p] = bits[i]; p++;
            a[p] = 0; b[p] = bits[i]; p++;
        }
        a[p] = 0; b[p] = 0; p++;
        a[p] = 1; b[p] = 0; p++;
        a[p] = 1; b[p] = 1; p++;   /* stop */
        for (; p < 400; p++) { a[p] = 1; b[p] = 1; }
        n = dec_i2c(a, b, 400, 0, 0, o, 32);
        CHECK(n == 4);
        CHECK(o[0].flags == I2C_START);
        CHECK(o[1].data == 0xA0 && (o[1].flags & I2C_ADDR) && !(o[1].flags & I2C_NACK));
        CHECK(o[2].data == 0xA5 && !(o[2].flags & I2C_ADDR));
        CHECK(o[3].flags == I2C_STOP);
    }

    /* spi mode 0, msb first, 8 bit: 0x9C, 0x3A */
    for (int cpha = 0; cpha < 2; cpha++)
        for (int cpol = 0; cpol < 2; cpol++)
            for (int msb = 0; msb < 2; msb++) {
                uint8_t w[2] = { 0x9C, 0x3A };
                int p = 10, k;
                for (int z = 0; z < N; z++) { a[z] = cpol; b[z] = 0; }
                for (i = 0; i < 2; i++)
                    for (k = 0; k < 8; k++) {
                        int bit = msb ? (w[i] >> (7 - k)) & 1 : (w[i] >> k) & 1;
                        /* data valid half a clock before the sampling edge */
                        for (int j = 0; j < 6; j++) {
                            b[p + j] = bit;
                            a[p + j] = (j >= 3) ? !cpol : cpol;
                        }
                        /* cpha=1: leading edge at j=0, trailing at j=3, data stable throughout */
                        if (cpha)
                            for (int j = 0; j < 6; j++)
                                a[p + j] = (j >= 3) ? cpol : !cpol;
                        p += 6;
                    }
                /* leading edge at j=3 (cpol->!cpol), trailing at next bit start */
                n = dec_spi(a, b, N, 0, 0, cpol, cpha, msb, 8, 0, o, 32);
                CHECK(n == 2);
                if (n == 2) { CHECK(o[0].data == 0x9C); CHECK(o[1].data == 0x3A); }
            }
    printf(fails ? "FAILED %d\n" : "ok\n", fails);
    return fails != 0;
}
