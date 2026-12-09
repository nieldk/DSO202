# GCC build of the stock DS202 APP 1.37

Builds the upstream IAR project with arm-none-eabi-gcc. No upstream source is stored here.

Usage
- Check out xjtuecho/MiniDSO locally.
- make SRC=/path/to/DS202-APP-1.37

What it does
- scripts/prepare.py converts Display.s, Startup.s and DFU_Bios.s to GNU syntax and builds a case-insensitive header shim.
- ds202.ld places the image at 0x08008000 (APP1 slot) with the 0x600 stack inside the 40KB SRAM.
- The closed ALL/Src/Ident.o from upstream is linked unchanged.

Result (arm-none-eabi-gcc 13.2.1, -Os, newlib-nano, soft float)
- Image: 88168 bytes at 0x08008000 (stock IAR image: 92380).
- RAM: 40632 bytes including the stack (stock: 40576). 328 bytes free.

Status: builds, links and runs on a DS202. Display.s needed fixes: BL inside IT blocks is rewritten as a skip branch, wide ADD/SUB immediates use ADDW/SUBW, and every label is flagged Thumb (newer ld rejects branches to untyped symbols). The BIOS stubs jump to the fixed address with `ldr.w pc` and leave R12 alone.

Protocol readout (experimental)
- gcc/src/dec_ui.c wraps Keys_Detect with `-Wl,--wrap`, so no stock source is changed.
- Short press of PWR steps through presets, then off: UART 8N1, 8E1, 8O1, 7E1, I2C, SPI m0 to m3 (8 bit, MSB first), SPI m0 16 bit, FFT 512, XY.
- UART: channel A, baud from the shortest pulse and shown, idle level by majority. A `*` after a byte marks a parity error.
- I2C: A = SCL, B = SDA. Shows S, P, bytes with R/W on the address and `!` for NACK.
- SPI: A = clock, B = data.
- FFT: channel A, 512 points, strongest three peaks. Needs depth <= 4K.
- XY: channel A on x, B on y, plotted straight to the wave window (src/xy.c). Needs depth <= 2K.
- Thresholds are the mid-range of each channel.
- Hex at y=205, ASCII at y=195, top of the wave window. Screen position is unchecked.
- Cost: about 2.6 KB of flash and 204 bytes of RAM. About 116 bytes remain above the reserved 0x600 stack.

Host test of the readout text (stubbed stock headers, no SRC needed)
    cd decoders && gcc -I. -o /tmp/tb test_baud.c decode.c -lm && /tmp/tb
    cd gcc/test && gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -Istubs -I../../decoders host_ui.c ../src/dec_ui.c ../../decoders/decode.c -o hu && ./hu
Asserts every preset against synthetic captures, a parity-error case and the no-signal dash.

## Bisecting a build that shows no GUI

`make SRC=... READOUT=0` builds the stock app without the decoders, FFT and the
`Keys_Detect` wrap. If that image boots and the default one does not, the fault
is in the readout code. `Reset_Handler` enables the FPU (CPACR) like the stock
startup does, in case the BIOS uses FPU instructions.

`TRACE=1` prints one line per `main()` step at the bottom left, `<` before the
call and `>` after it, each held for 0.6 s. It also marks the first two passes
of `Process` and `__DrawWindow` in the main loop. The last line shown is the step
that hangs. Use with `READOUT=0`.

## Inline asm in the stock sources

`SetPixel` and `WaveLtdOut` are written as raw asm that uses R0 to R3 and
`BX LR` without telling the compiler. The build therefore uses
`-fno-inline -fno-ipa-cp -fno-ipa-sra -fno-ipa-ra`. Without them GCC keeps
`ClrScrn`'s loop counter in R3 across the `SetPixel` call, the loop never
ends, and the screen stays on the boot logo.

`POPUP=0` builds the readout without the popup (direct text on the screen, may flicker). Use it to tell a popup problem from a decoder problem.

Decoding runs only when `Process` restarts the capture. Menu and key code
also call `ADC_Start`; drawing the popup there corrupted the stock menu
state and froze the app when leaving the menu.

FAULT=1 (default) points the four fault vectors at a reporter in dec_ui.c.
On a fault the screen shows the fault kind, stacked PC and LR, CFSR and BFAR,
then stops. Look the PC up with `arm-none-eabi-addr2line -e build/ds202app.elf`.

BIOS stubs are `ldr.w pc, =addr` (the address comes from a literal, so there is no
relocation to an absolute address, which newer ld rejects as ARM or Thumb
unknown). The earlier `ldr ip` + `bx ip` stubs clobbered R12, which Display.S uses as the popup right edge, so any popup was
drawn to the end of the window and read past the popup buffer (HardFault).

Key click beeps (50 ms) are dropped by default. `make QUIET=0` keeps them.
The stock Option page also has a Volume setting.

Default capture depth: `DEPTH_IDX=3` (8K) is the default. `prepare.py` writes a copy of the stock `Menu.c` with the Depth default changed in `PopMenu1_Value` and `PopMenu1_CValue`, and the Makefile builds that copy. `DEPTH_IDX=2` gives the stock 4K. At 8K the FFT is off (it needs 4K or less). A parameter file loaded from the USB disk at start still overrides the default.

Auto depth: entering the FFT mode sets Depth to 4K, leaving it sets 8K. Other mode changes leave Depth alone. Nothing changes while the scope is stopped. The Window position is reset by the same rule as the stock Depth menu.

RAM: the 1.37 build has 8 bytes of RAM left, so the readout buffers are `COLS 40` and `NITEM 12`. The decoder shows at most 12 frames. Checked only in the emulator (boot, popup render, cycling all modes), not on a DS202.

Host test of the .SR writer (srsave.c), run from `gcc/test`; it writes `/tmp/t.sr` and checks the zip and the sample values:

    gcc -std=gnu11 -D_DEFAULT_SOURCE -Istubs_sr ../src/srsave.c host_sr.c -o hsr && ./hsr 3 && python3 test_sr.py 8192
