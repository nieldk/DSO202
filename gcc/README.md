# GCC build of the stock DS202 APP 1.28

Builds the upstream IAR project with arm-none-eabi-gcc. No upstream source is stored here.

Usage
- Check out xjtuecho/MiniDSO locally.
- make SRC=/path/to/MiniDSO/DS202/DS202_APP_1.28

What it does
- scripts/prepare.py converts Display.s, Startup.s and DFU_Bios.s to GNU syntax and builds a case-insensitive header shim.
- ds202.ld places the image at 0x08008000 (APP1 slot) with the 0x600 stack inside the 40KB SRAM.
- The closed ALL/Src/Ident.o from upstream is linked unchanged.

Result (arm-none-eabi-gcc 13.2.1, -Os, newlib-nano, soft float)
- Image: 88168 bytes at 0x08008000 (stock IAR image: 92380).
- RAM: 40632 bytes including the stack (stock: 40576). 328 bytes free.

Status: builds and links. Not run on hardware. Display.s needed fixes: BL inside IT blocks is rewritten as a skip branch, wide ADD/SUB immediates use ADDW/SUBW, and every label is flagged Thumb (newer ld rejects branches to untyped symbols). The BIOS stubs load the fixed address with ldr/bx instead of b.w.

Protocol readout (experimental, not run on hardware)
- gcc/src/dec_ui.c wraps Keys_Detect with `-Wl,--wrap`, so no stock source is changed.
- Short press of PWR cycles off, UART, I2C, SPI.
- UART: channel A, 8N1, baud from the shortest pulse, idle level by majority.
- I2C: A = SCL, B = SDA. Shows S, P, bytes with R/W on the address and `!` for NACK.
- SPI: A = clock, B = data, mode 0, MSB first, 8 bits.
- Thresholds are the mid-range of each channel.
- Hex at y=205, ASCII at y=195, top of the wave window. Screen position is unchecked.
- Cost: about 1.0 KB of flash and 192 bytes of RAM. About 128 bytes remain above the reserved 0x600 stack.

Host test of the readout text (stubbed stock headers, no SRC needed)
    cd gcc/test && gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -Istubs -I../../decoders host_ui.c ../src/dec_ui.c ../../decoders/decode.c -o hu && ./hu
Checked: UART `48 69 21`, I2C `S A0W 3C P`, SPI `9C 3A`, and a dash when there is no signal.
