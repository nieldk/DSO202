#include <stdio.h>
#include <string.h>
#include "decode.h"
#define N 4000
static uint16_t a[N], b[N];
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void uart_wave(const uint8_t *msg, int len, int spb, int parity, int inv)
{
    int p = 40, i, k;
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
    uart_wave(m, 1, 10, 1, 0);
    n = dec_uart(a, N, 100, 0, 160, 8, 2, o, 32);
    CHECK(n == 1 && (o[0].flags & DEC_PE));

    /* idle glitch shorter than half a bit is not a start bit */
    uart_wave(m, 3, 12, 0, 0);
    a[20] = 20; a[21] = 20; a[22] = 20;
    n = dec_uart(a, N, 100, 0, 12 * 16, 8, 0, o, 32);
    CHECK(n == 3);
    /* break: line low for 3 frames between two bytes, then the next byte */
    {
        int spb = 12, z;
        uart_wave(m, 2, spb, 0, 0);          /* 'H' 'i' end at p */
        for (z = 40 + 2 * spb * 11; z < 40 + 2 * spb * 11 + 3 * spb * 10; z++) a[z] = 20;
        n = dec_uart(a, N, 100, 0, spb * 16, 8, 0, o, 32);
        CHECK(n == 3);
        if (n == 3) {
            CHECK(o[2].data == 0 && o[2].flags == (DEC_FE | DEC_BRK));
            CHECK(o[0].flags == 0 && o[1].flags == 0);
        }
    }
    /* a line still held low at the end of the buffer is not a break */
    uart_wave(m, 2, 12, 0, 0);
    for (int z = 40 + 2 * 12 * 11; z < N; z++) a[z] = 20;
    n = dec_uart(a, N, 100, 0, 12 * 16, 8, 0, o, 32);
    CHECK(n == 2);
    /* a byte with a bad stop bit is still dropped, not a break */
    uart_wave(m, 1, 12, 0, 0);
    for (int z = 40 + 9 * 12; z < 40 + 11 * 12; z++) a[z] = 20;
    n = dec_uart(a, N, 100, 0, 12 * 16, 8, 0, o, 32);
    for (i = 0; i < n; i++)
        CHECK(!(o[i].flags & DEC_BRK) && o[i].data != 0x48);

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
