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
