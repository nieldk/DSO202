/* Hardware-free protocol decoders. Caller owns all buffers.
   Samples are uint16_t (raw 12-bit ADC values work as is). */
#ifndef DECODE_H
#define DECODE_H
#include <stdint.h>

#define DEC_PE 1   /* parity error */
#define DEC_FE 2   /* framing error */
#define DEC_BRK 4  /* break: line active for a whole frame, data 0, with DEC_FE */

typedef struct {
    uint16_t pos;    /* sample index of the frame start */
    uint16_t data;   /* decoded word */
    uint8_t  flags;  /* DEC_* or, for i2c, I2C_* */
} dec_item_t;

/* UART. thr: threshold in sample units; inv: 1 for RS232 polarity (idle low).
   spb16: samples per bit * 16. nbits 5..9. parity: 0 none, 1 odd, 2 even.
   Returns item count (<= max). */
uint16_t dec_uart(const uint16_t *s, uint16_t n, uint16_t thr, uint8_t inv,
                  uint16_t spb16, uint8_t nbits, uint8_t parity,
                  dec_item_t *out, uint16_t max);

/* Shortest complete run (>= 2 samples) between threshold crossings, times 16.
   The runs cut by the start and end of the buffer are ignored.
   For UART data this is one bit. Returns 0 if there are no runs. */
uint16_t dec_autobit(const uint16_t *s, uint16_t n, uint16_t thr);

#define I2C_START 0x10
#define I2C_STOP  0x20
#define I2C_NACK  0x01
#define I2C_ADDR  0x40  /* first byte after a start: data = addr<<1 | rw */

/* I2C. One sample per time step for scl and sda, each with its own
   threshold. Returns item count. */
uint16_t dec_i2c(const uint16_t *scl, const uint16_t *sda, uint16_t n,
                 uint16_t thr_scl, uint16_t thr_sda,
                 dec_item_t *out, uint16_t max);

/* SPI. cpol/cpha as usual, msb_first 0/1, nbits 1..16.
   gap: idle clock samples that restart a word (0 = never). */
uint16_t dec_spi(const uint16_t *clk, const uint16_t *dat, uint16_t n,
                 uint16_t thr_clk, uint16_t thr_dat, uint8_t cpol, uint8_t cpha, uint8_t msb_first,
                 uint8_t nbits, uint16_t gap, dec_item_t *out, uint16_t max);
#endif
