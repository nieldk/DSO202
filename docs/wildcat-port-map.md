# Wildcat V6.5 to DS202 port map

Sources: MotoMaxis/DS203-DSOQuad (WildcatV6.5) and xjtuecho/MiniDSO (DS202/DS202_APP_1.28). Both read as downloaded text, encoding converted.

Method and limits
- Function boundaries come from definition lines, not a C parser. Counts are approximate.
- "Hardware-free" means the function body has none of: `__Set`, `__Get`, `__Set_Param`, `__Read_FIFO`, FIFO or FPGA names, direct TIMx/GPIO/DAC/DMA/USART/ADC/RCC register access, `__LCD_*` display calls, flash/disk/file BIOS calls. Functions that reach hardware only through shared globals are counted as free.
- Line numbers refer to WildcatV6.5 files. Effort ratings are my estimate, not measured.

## 1. Code split by file (functions found, lines, hardware-free lines)

| File | Functions | Lines | Hardware-free lines |
|---|---|---|---|
| Main.c | 29 | 3344 | 332 |
| Process.c | 46 | 2827 | 605 |
| Menu.c | 30 | 2153 | 759 |
| Draw.c | 45 | 2040 | 959 |
| Files.c | 27 | 1395 | 127 |
| Interrupt.c | 69 | 656 | 352 |
| Function.c | 20 | 690 | 607 |
| Calibrat.c | 2 | 535 | 0 |
| Total | 268 | 13640 | 3741 |

## 2. Feature map

| Feature | Wildcat source | DS203 coupling | DS202 target | Effort |
|---|---|---|---|---|
| Serial decoders (UART, SPI, I2C) | Draw.c: Uart L1258, Spi L1683, i2c L1833, plus LoadChars, PrintUart, SpiChart, PrintDir | None in the decoder bodies. They threshold `DataBuf[i] & 0xFF` minus `ADCoffset` against `Ch1TLevel`, so they run on analog samples, not on the digital C/D bits | Feed them an 8-bit view of the DS202 ADC data | S to M |
| FFT | Function.c: fix_fft L583. Process.c: FFTdownConvert L539 | fix_fft is clean. FFTdownConvert uses 3 `__Set`, 2 `__Set_Param`, FIFO | Keep fix_fft. Rework FFTdownConvert on the DS202 sample buffer | S, then M |
| Waveform drawing, XY, cursors | Draw.c: Draw_Row L437, Draw_Window L676, LoadXYBuffer L1115. Menu.c: DisplaySamples L1504 | 97 `__LCD_*` and row-buffer calls in Draw.c. DisplaySamples has 8 FPGA mentions and 13 register lines | Map LCD calls to `__SetBlock`, `__SetPixel`, `__SendPixels`. Drop FPGA paths | M |
| Acquisition and trigger (core) | Process.c: Synchro L2213, Process L1065, TransferFIFO L2607, Update_Base L472, Update_Trig L938, SetTthreshold L3170, Update_Range L448. Main.c: main L195 | Synchro: 26 `__Set`, 14 `__Get`, 23 FIFO, 22 FPGA. main: 34 `__Get`, 33 FPGA mentions, 2629 lines | Rebuild on the DS202 path: `__Ctrl(SMPL_*)`, DMA `CNDTR` polling, software trigger (DS202 Process.c, 628 lines) | L |
| Generator and AWG | Process.c: Update_Output L699, ResetDMA2_Ch4Params L899, CalculateArbtTimer L913. Menu.c: OutputAdjust L1440, TIM_2IRQControl L1417. Interrupt.c: TIM2_IRQHandler L153, TIM4_IRQHandler L413. Main.c: PWMscaleReset L3203, PWMdutyControl L3197 | Update_Output alone has 72 F1 register lines (TIM2/4/7, DAC, DMA2, GPIO, USART1, AFIO) and DS203 pin routing | DS202 BIOS `__Ctrl(OUT_MOD, OUT_PSC, OUT_ARR, OUT_WTH, DAC_TIM, OUT_CNT, OUT_BUF, OUT_VAN)` and `__Info(SIN_TAB, TRG_TAB, SAW_TAB)`. Wildcat's finer control needs F3 register rewrites | L, optional |
| Calibration | Calibrat.c: Calibrat L32 (521 lines) | 15 `__Set`, 12 LCD calls, DS203 front end | DS202 has its own tables (`GK`, `KgB`, `KpB`) and `AOFFSET`/`BOFFSET`. Re-measure | M |
| Storage and files | Files.c (27 functions) | 51 BIOS flash/disk/file calls (`__OpenFileWr` etc.) | DS202 has its own FAT12.c, Disk.c, Files.c | M |
| Interrupts and timers | Interrupt.c (69 handlers, 66 hardware-free) | Real work in TIM2/3/4 only | DS202 uses SysTick, TIM6, USB, EXTI9_5 (touch) | S to M |
| Input and menus | Function.c: Read_Keys L393. Menu.c (30 functions, 759 hardware-free lines) | Key-driven navigation | DS202 has PWR and RUN keys plus a touchscreen and its own 2155-line Menu.c | L |
| Battery | Menu.c: Update_Battery L1102 (2 `__Get`) | BIOS `V_BATTERY` | AXP192 via `__Info(P_VBAT, P_ICHG, ...)` | S |

Not located: persistence mode. I did not find it by function name, so it is unmapped.

## 3. Static RAM (named buffers over 400 bytes, V6.5)

| Buffer | Bytes |
|---|---|
| DataBuf (u32 x 4096) | 16384 |
| fr and fi (FFT, 2048 each) | 4096 |
| FileBuff | 1600 |
| TrackBuff | 1588 |
| ATT_DATA | 1440 |
| RMSdata | 1400 |
| OsFFTData | 1400 |
| LCD_Buffer | 960 |
| Sinewave | 768 |
| Base2, Base3, Base4 Buffer | 1206 |
| Listed total | 30842 |

- SecBuff depends on `LARGEST_SECTOR_SIZE`, which I did not resolve, so it is not counted.
- V5.6 link map: `.data` 0x6FC plus `.bss` 0x9F64, about 42.6KB. No V6.5 map exists in the repo.
- STM32F303VC per ST: up to 40KB SRAM plus 8KB CCM.
- Stock DS202 app measurements are in section 3a.

## 3a. Stock DS202 APP 1.28 measurements (historical, the project now builds 1.37) (from the prebuilt ALL.out and DS202APP.hex)

Flash
- Image: 92380 bytes at 0x08008000 to 0x0801E8DC.
- APP1 slot: 0x08008000 to 0x08020000 (96KB), next slot `APP_SECD` at 0x08020000. The stock app fits its slot.
- Wildcat V6.5 image: 198280 bytes in 3 ranges. It only fits if repacked into 0x08008000 to 0x0803D000 (217088 bytes), which takes both app slots.

Static RAM (SRAM at 0x20000000)
- Used: 40576 bytes of 40960 (0x2BC + 0x95C4 + 0x600). 384 bytes free.
- Smpl: 32768 bytes, 8192 words of 4 bytes (two channels). DiskBuf (USB mass storage): 4156. FileBuff: 912.
- CCM (0x10000000, 8KB): used as the display VRAM (`V_Buf = VRAM_PTR`).

Fit estimate (rough, mixes V5.6 and V6.5 figures)
- Wildcat DataBuf is 16384 bytes (4096 words), half of Smpl. Reusing that size frees 16384 bytes of SRAM.
- Stock RAM outside Smpl is 7808 bytes (USB, file and system buffers).
- Wildcat static RAM is about 42.6KB in the V5.6 map. 42.6KB plus 7.8KB, minus overlap in file buffers, is roughly 50KB against 48KB total (40KB SRAM plus 8KB CCM).
- CCM is taken by VRAM, so effective headroom is smaller. The port needs buffer trimming (candidates: FFT arrays fr/fi 4096, RMSdata and OsFFTData 2800, TrackBuff 1588, Base2 to Base4 1206) or a shorter capture depth.

Licenses
- GitHub reports `license: null` for both xjtuecho/MiniDSO and MotoMaxis/DS203-DSOQuad (the latter is a fork of jelinj8/dso203). No third-party source is included in this repo.

## 4. Suggested order

1. Create the DS202 build with Wildcat's hardware-free functions behind the DS202 BIOS (Function.c first, then the Draw.c decoders).
2. Port display features onto the DS202 LCD calls.
3. Replace the acquisition core using the DS202 sampling path.
4. Port FFT and measurement features on top of it.
5. Do the generator, calibration and menu work last. Check RAM at each step.

## 5. Not verified

- The V6.5 RAM footprint (no map in the repo).
- The hardware-free counts are a screen only. Check the real build.
