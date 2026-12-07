Hardware-free UART, I2C and SPI decoders. Written from the protocols, not copied from Wildcat.

- No globals, no heap. Samples are uint16_t, so raw 12-bit ADC data (Smpl in the stock app) can be passed directly. The caller passes sample buffers and an output array.
- Cortex-M4 -Os: about 1 KB of code, no RAM.
- Host test: `gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined decode.c test_decode.c -o t && ./t`
- Covered: UART (both polarities, parity none/odd/even, 8 to 33 samples per bit), I2C start/stop/address/ack, SPI all four modes, both bit orders.
- Not covered yet: UART break and glitch handling, I2C repeated start tested only through the start path, SPI chip select.
