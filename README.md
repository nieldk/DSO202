# DSO202

Wildcat-style features for the Miniware DS202 (STM32F303VC), built on the stock DS202 APP 1.28.

Status: the GCC build links and the decoders pass host tests. Nothing has been run on a DS202 yet.

## What is here

| Path | Content |
|---|---|
| `gcc/` | GCC build of the stock APP 1.28, plus the protocol readout (`gcc/src/dec_ui.c`) |
| `decoders/` | Hardware-free UART, I2C and SPI decoders with host tests |
| `docs/wildcat-port-map.md` | Wildcat feature to source map, flash and RAM measurements |

No third-party source is stored here. Neither reference repo showed a license file.

## Build

Needs arm-none-eabi-gcc, binutils, make and python3.

    git clone https://github.com/xjtuecho/MiniDSO.git
    git clone https://github.com/nieldk/DSO202.git
    cd DSO202/gcc
    make SRC=/path/to/MiniDSO/DS202/DS202_APP_1.28

Output: `build/ds202app.elf` and `build/ds202app.hex`, linked for 0x08008000 (APP1 slot).
After a `git pull` or any change to `scripts/prepare.py`, run `make clean` first so `build/gen` is regenerated.
Expected size with arm-none-eabi-gcc 13 to 15: about 90 KB of text and 40.3 KB of bss (the 0x600 stack included). A link error about RAM overflow means the app no longer fits.
The `wchar_t` warning for the closed `Ident.o` is harmless.

## Flash

The upstream tree has no flashing instructions, and the loader lives in the closed DFU region (0x08000000 to 0x08007FFF), so this is not confirmed from the source.

Reported by the repo owner: the DS202 is flashed by copying the `.hex` file onto its USB drive (drag and drop). Copy `gcc/build/ds202app.hex` the same way you would the stock `DS202APP.hex`. How to put the device in loader mode is not documented here.

Keep the stock `DS202APP.hex` so you can restore it. The build is linked for the APP1 slot at 0x08008000 and leaves the DFU region alone.

## Use the protocol readout

Short press of PWR steps through the presets, then off:

1. UART 8N1, 8E1, 8O1, 7E1
2. I2C
3. SPI m0, m1, m2, m3 (8 bit, MSB first), SPI m0 16 bit
4. FFT 512

Wiring and behaviour
- UART: signal on channel A. The baud rate is measured from the shortest pulse and shown, snapped to a standard rate within 3%. It is shown only for timebases of 10 uS/div and slower, where the sample rate is real. The rate comes from the stock timer tables, 144 MHz / (PSC x ARR), which match the 25 pixels per division scale. A `*` after a byte marks a parity error.
- I2C: channel A = SCL, channel B = SDA. Shows `S`, `P`, bytes, `R` or `W` after the address, `!` for NACK.
- SPI: channel A = clock, channel B = data.
- FFT: channel A, 512 points from the start of the capture, Hann window. Shows the three strongest peaks, for example `FFT 512 19.53k`, with interpolation between bins (error under 0.1 bin in the host test). It needs a capture depth of 4K or less and a timebase from 10 uS/div to 5 mS/div. The workspace is the unused upper half of channel A in `Smpl`, so it costs no extra RAM.
- Each channel's threshold is the middle of its min and max. The signal needs at least 200 counts peak to peak.
- Hex shows at the top of the wave window (y=205) with ASCII below (y=195).
- If the line shows a dash, there is no usable signal. UART needs at least 3 samples per bit, so slow the timebase down until bits are wider.

First hardware test: UART 9600 8N1 on channel A, send a short string, press PWR once.

## Test without hardware

    cd decoders
    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined decode.c test_decode.c -o t && ./t

    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined fft.c test_fft.c -lm -o tf && ./tf

    cd ../gcc/test
    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -Istubs -I../../decoders host_ui.c ../src/dec_ui.c ../../decoders/decode.c ../../decoders/fft.c -lm -o hu && ./hu

All three print `ok` or `all ok`.

## Known limits

- Unverified on hardware: screen position of the readout, PWR key handling, capture timing.
- RAM is tight: about 116 bytes remain above the reserved 0x600 stack.
- SPI mode and word size are presets, not free settings. I2C uses 7-bit addresses only.
- No UART break or glitch handling, no SPI chip select.
- The FFT time per pass is not measured. It runs on every main-loop pass while the preset is active.

## Reference trees

- DS202 stock app source: xjtuecho/MiniDSO, DS202/DS202_APP_1.28
- Wildcat DS203 firmware: MotoMaxis/DS203-DSOQuad, WildcatV6.5
