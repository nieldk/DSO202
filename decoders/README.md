Hardware-free UART, I2C and SPI decoders. Written from the protocols, not copied from Wildcat.

- No globals, no heap. Samples are uint16_t, so raw 12-bit ADC data (Smpl in the stock app) can be passed directly. The caller passes sample buffers and an output array.
- Cortex-M4 -Os: about 1 KB of code, no RAM.
- Host test: `gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined decode.c test_decode.c -o t && ./t`
- Covered: UART (both polarities, parity none/odd/even, 8 to 33 samples per bit), I2C start/stop/address/ack, SPI all four modes, both bit orders.
- Not covered yet: UART break and glitch handling, I2C repeated start tested only through the start path, SPI chip select.

FFT (fft.c, 1.2 KB): 512 point fixed point, Hann window, mean removed, no static RAM. `fft_spectrum` needs two int16 arrays of 512 from the caller. Test: `gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined fft.c test_fft.c -lm -o tf && ./tf`. Peak frequency error is under 0.1 bin on tones between bins. The Hann window and per-stage scaling leave a sine's magnitude at about a quarter of its amplitude.

UART start: `dec_uart` begins at the first idle of nbits+1 bit times when that idle starts within `DEC_LEAD_FRAMES` (3) frames of the buffer start, so bits of a frame cut by the capture start are not decoded. `-DDEC_LEAD_FRAMES=0` disables it.
