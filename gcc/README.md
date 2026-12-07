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

UART readout (experimental, not run on hardware)
- gcc/src/dec_ui.c wraps Keys_Detect with `-Wl,--wrap`, so no stock source is changed.
- Short press of PWR toggles it. Channel A, 8N1, baud found from the shortest pulse, threshold at mid-range, idle level by majority.
- Draws 16 bytes as hex (y=205) and ASCII (y=195) at the top of the wave window. Screen position is unchecked.
- Cost: 912 bytes of flash, 192 bytes of RAM. 132 bytes remain above the reserved 0x600 stack.
