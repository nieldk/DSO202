# DSO202

Wildcat-style features for the Miniware DS202 (STM32F303VC), built from the stock DS202 APP 1.37 source with a GCC toolchain.

![IMG_000.BMP](https://github.com/user-attachments/files/36039757/IMG_000.BMP)

Status: the UART readout has been used on a DS202 (9600 to 230400 baud decoded). FFT and XY are confirmed on a DS202 as well. I2C and SPI have only passed host tests and the emulator. The 1.37 build runs on a DS202: the short PWR press (decoder presets) and the About screen are confirmed.

## What is here

| Path | Content |
|---|---|
| `gcc/` | GCC build of the stock APP 1.37, plus the protocol readout (`gcc/src/dec_ui.c`) |
| `tools/ds202flash.py` | Flash script for the DFU disk |
| `decoders/` | Hardware-free UART, I2C and SPI decoders with host tests |
| `docs/wildcat-port-map.md` | Wildcat feature to source map, flash and RAM measurements |

No third-party source is stored here. Neither reference repo showed a license file.

## Build

Needs arm-none-eabi-gcc, binutils, make and python3.

    git clone https://github.com/nieldk/DSO202.git
    cd DSO202/gcc
    make SRC=/path/to/stock/source

`SRC` is the stock APP 1.37 source: the Miniware release, kept at `nieldk/DS202-APP-1.37` (use the repo root). APP 1.28 is no longer supported.

`make SRC=...` builds both versions. `make SRC=... SLOT=A` or `SLOT=B` builds one. Each hex is also copied to `build/ds202app_APP1.hex` and `build/ds202app_APP2.hex`.

| Slot | Hex | Linked at | Size | Settings file |
| --- | --- | --- | --- | --- |
| A, APP1 (default boot) | `build/ds202app.hex`, `build/ds202app_APP1.hex` | 0x08008000, up to 0x0803D000 (217,088 bytes) | 109,088 bytes, ends at 0x08022A1F | `<serial>.PAR` |
| B, APP2 (pause key at power-on) | `build/b/ds202app.hex`, `build/ds202app_APP2.hex` | 0x08020000, up to 0x0803D000 (118,784 bytes) | 109,088 bytes, 9,696 free | `<serial>.PA2` |

Slot B uses the stock APP2 switches of the stock source: vector table at 0x20000, title APP2, the `.PA2` settings file and a `2` as the first digit of saved file names. `scripts/prepare.py` selects them in generated copies of `Main.c`, `Files.c` and `Draw.c`. Slot A (RAM: 16 bytes free) is more than the 96 KB of the APP1 slot, so it also takes the first part of the APP2 area. Slot B (RAM: 24 bytes free) stays inside the APP2 area, so a stock APP1 can sit next to it and stay the default boot. Not tested on a DS202: whether the loader accepts the slot B hex and starts it with the pause key.

**Do not flash a stock APP2 (or any other image at 0x08020000 or above) on top of either version.** The loader programs whatever the hex contains and the app cannot stop it. The tail of the image, including the touch controller firmware blob that `CTP_Upgrade` writes to the touch chip, would be overwritten, and the app would run with damaged code. To get back to stock, flash the full stock APP1 hex (slot A) or the stock APP2 hex (slot B), which rewrite their own area. A boot-time image check was considered and left out. Flashing a stock APP1 does not touch the slot B version, and slot A is only safe to flash when APP2 holds nothing you need.
After a `git pull` or a change to `scripts/prepare.py`, run `make clean` first so `build/gen` is regenerated. A change of `SRC` is detected by the Makefile.
Expected size with arm-none-eabi-gcc 13 to 15: about 90 to 100 KB of text. RAM is 0xA000 bytes with a 0x600 stack. A link error about RAM overflow means the app no longer fits.
The `wchar_t` warning for the closed `Ident.o` is harmless.

Build options (`make VAR=value`):

| Option | Default | Effect |
|---|---|---|
| `DEPTH_IDX` | 3 | Default capture depth: 0 = 1K, 1 = 2K, 2 = 4K, 3 = 8K |
| `STYLE` | 1 | 1 gives the stock menus, popups and dialogs the dark look of the decoder popup (dark box, white text and border; right menu rows dark, selected row green). 0 keeps the stock white boxes and bars |
| `NOISE` | 1 | Passes of a 1-2-1 smoothing filter over each finished capture, before the stock code draws and measures it (`gcc/src/smooth.c`). One pass cuts random sample noise to about 0.6 (host test, uniform noise); an edge spreads over two samples. 2 gives about 0.4. 0 is off. |
| `SRSAVE` | 1 | The stock Save .CSV entry (menu label now `.SR`) writes `DATAnnn.SR`, a sigrok session that PulseView opens with File, Open (`gcc/src/srsave.c`). Two analog channels, CH1 and CH2, as float32 volts, one file per channel, stored in the zip without compression, at the capture sample rate (timer tables, as the decoders use). The volts follow the stock vertical scale and probe setting, with 0 V at the zero level of the input, so the trace position does not matter. With `NOISE` on, the saved samples are the smoothed ones. The saved sample rate was checked on a UART capture: PulseView's UART decoder gave the right text at the right baud. 0 keeps the stock coarse CSV. Opens in PulseView (checked on a DS202 capture). The channels are analog, so for a protocol decoder set the trace Conversion to a threshold first, then assign the converted row. Metadata follows libsigrok for analog-only sessions (no capturefile or total probes); CRCs are computed on the written bytes. Also checked with a host test and Python `zipfile` |
| `USBSAVE` | 1 | Disconnects the USB port while parameters, DAT, BUF and CSV/SR are saved (`gcc/src/usbsave.c`), as the stock Save .BMP and .SVG already do with `__USB_Port`. Without it a PC that has the disk mounted can overwrite the saved `.PAR` with its old FAT, and the scope boots with factory settings. The port stays off for 200 ms before each save and the PC sees the disk disappear and return. Confirmed on a DS202 with the disk mounted on a PC. 0 leaves the port connected |
| `KEEPPAR` | 1 | Needs `USBSAVE=1`. Also reads the stored settings at boot with the USB port off and retries, because a read that collides with the PC enumerating the disk fails silently and gives factory settings. The stock app treats the first boot after flashing as a calibration: it restores the factory settings and saves them over the stored `.PAR` (`Main.c`, "Automatic calibration on the first firmware write"). This skips that save, so the stored settings are loaded as usual. 0 keeps the stock reset |
| `QUIET` | 1 | 1 removes the key click beep. 0 keeps it |
| `RUNS` | 1 | 1 shows the first run lengths next to the UART baud |
| `FAST20` | 0 | 1 is experimental: 20 us/div samples at 2.48 MHz instead of 1.24 MHz. Tried on a DS202: UART decodes, but not reliably. The waveform time axis may be off at that timebase |
| `FAULT` | 1 | 1 shows a fault screen (PC, LR, CFSR, BFAR) instead of a continuous tone |
| `POPUP` | 1 | 0 draws the readout directly on the screen |
| `READOUT` | 1 | 0 builds the stock app without the decoders and FFT |
| `TRACE` | 0 | 1 builds the BIOS call trace version |

## Flash

Source: DS202 User Manual V1.0, chapter 8 "Firmware upgrades". The loader is in the closed DFU region (0x08000000 to 0x08007FFF), which this build leaves alone.

1. Long press the Power button for 4 seconds to enter DFU mode. The indicator light flickers.
2. Connect the DS202 to the PC with a USB cable. A removable disk named `DFU V3_xx_D` appears (V3_40_D and V3_60_D seen).
3. Copy the `.hex` file to the root of that disk, or run the script below. Use `gcc/build/ds202app_APP1.hex` (slot A) or `gcc/build/ds202app_APP2.hex` (slot B). The manual's example is named `DS202APP.hex`, so copy it under that name.
4. When the extension changes from `hex` to `rdy`, restart the DS202. The upgrade is finished.

Miniware's own 1.32 and later releases ask for the disk to be formatted after the upgrade (forum note, not checked here), so keep the stock package to restore.

### Script

`tools/ds202flash.py` does steps 2 to 4. It checks that the hex is valid and inside the APP area (0x08008000 to 0x0803FFFF) and finds the DFU disk. On Windows it then writes the FAT12 sectors directly (raw mode). On Linux and macOS it copies the file as `DS202APP.HEX`, waits for the `.RDY` rename and reports `.RDY` or `.ERR`; the DS202 drops off USB while it programs, so the script waits for the disk to come back.

    python3 tools/ds202flash.py gcc/build/ds202app.hex
    python3 tools/ds202flash.py gcc/build/ds202app.hex --disk /run/media/$USER/DFU_V3_40_D
    python3 tools/ds202flash.py --list

The disk must be mounted. Raw mode writes the FAT12 sectors directly. It is the default on Windows (`py tools/ds202flash.py gcc/build/ds202app.hex`, or `--raw D:` to name the drive) and works on a DS202 with DFU V3_60_D. `--raw /dev/sdX` also works on Linux with root. `--copy` selects copy mode on Windows; on the same unit it ended with the disk disconnecting and no confirmation.

Copy mode is tested only against a temporary directory with a simulated rename. Raw mode is confirmed on one DS202 (Windows, DFU V3_60_D) and checks the geometry first: it refuses to write if the boot sector or the `DFU V` label do not match.

The stock firmware downloads from www.minidso.com. Keep the stock package so you can restore it the same way.


## Use the protocol readout

Short press of PWR steps through the presets, then off. On 1.37 the stock short press means standby (screen off), so the readout takes that press instead. The screen still goes to standby after the stock timeout, a long press opens the power menu, and a press while the screen is off only wakes it. Presets:

1. UART 8N1, 8E1, 8O1, 7E1
2. I2C
3. SPI m0, m1, m2, m3 (8 bit, MSB first), SPI m0 16 bit
4. FFT 512
5. XY

Wiring and behaviour
- UART: signal on channel A. The baud rate is measured from the shortest pulse and shown, snapped to a standard rate within 3%. It is shown only for timebases of 10 uS/div and slower, where the sample rate is real. The rate comes from the stock timer tables, 144 MHz / (PSC x ARR), which match the 25 pixels per division scale. A `*` after a byte marks a parity error, a `!` marks a break (`00`: line held active for more than a frame and then released). A start bit that is not still active at its centre is ignored, so a short glitch on the idle line gives no byte.
- I2C: channel A = SCL, channel B = SDA. Shows `S`, `P`, bytes, `R` or `W` after the address, `!` for NACK.
- SPI: channel A = clock, channel B = data.
- About: the stock About menu entry showed `ABOUT_F.BMP` from the USB disk, or an error popup if the file was missing. It now draws a text screen from the app (`gcc/src/about.c`, linked in with `--wrap=Open_Bmp`): name, Phreakbyte edition, app version and build date, repository, decoders. The file on the disk is no longer read. A `READOUT=0` build keeps the stock behaviour. The screen also shows the stack peak: the unused stack area is filled with a pattern at the first key scan and the About screen reports how much of the area has been touched since (bytes used / bytes reserved). Open every menu, popup and decoder first, then read it; the free stack is the headroom for new features. A small line above the decoder list shows the live output-generator timers: `T2 psc/arr/ccr3 e c` for the square output (TIM2) and `T7 psc/arr e` for the analog DAC output (TIM7), `e` and `c` being counter on and compare output on. It is read-only, to check whether the WaveOut setting reached the hardware. Confirmed on a DS202: with Sine 1KHz set it reads `T7 1/199 e1`, which is 1 kHz at 180 points per period.
- Product Info: the stock popup (seven rows) is now a full page (`gcc/src/product.c`, linked in with `--wrap=Product_Pop`): product, hardware version, MCU, LCD, DFU, disk name and capacity, serial, flash size, 96 bit unique ID, battery voltage. The M key closes it, as for About. The strings come from the BIOS `__Info` calls; flash size and ID are read from the STM32F30x system memory. A `READOUT=0` build keeps the stock popup.
- FFT: channel A, 512 points from the start of the capture, Hann window. Shows the three strongest peaks, for example `FFT 512 19.53k`, with interpolation between bins (error under 0.1 bin in the host test; on a DS202 the 1 kHz sine from WaveOut reads `999.1` at 5 mS/div). It needs a capture depth of 4K or less (selecting the FFT mode switches Depth to 4K, leaving it switches back to 8K, unless the scope is stopped) and a timebase from 10 uS/div to 5 mS/div. When it cannot run it shows the reason instead of a reading: `d>4K` (depth above 4K, for example after STOP, press RUN and then PWR twice), `t>5ms`, `t<10us` or `low` (channel A swing under 48 counts). The workspace is the unused upper half of channel A in `Smpl`, so it costs no extra RAM.
- XY: channel A on x, channel B on y, in the wave window (`gcc/src/xy.c`). The plot is 201 x 201 pixels, 4 divisions each way at the stock 25 px per division and the current volts per division, with 0 V at the centre. Samples beyond the range stick to the border. It plots the first 2048 samples of each capture, straight to the LCD: the stock waveform repaint is skipped (`--wrap=__DrawWindow`) and only pixels that changed since the last frame are written, using two bitmaps in the unused part of `Smpl`, so it does not flicker and needs no extra RAM. Popups and menus get the window back and the plot repaints when they close. The stock trace position, cursors and window grid are not shown while XY is on. Needs depth 2K or less: entering XY sets 2K and leaving it sets 8K. Confirmed on a DS202.
- Each channel's threshold is the middle of its min and max. The signal needs at least 48 counts peak to peak (idle noise measures 8 to 15).
- The depth defaults to 8K. Entering the FFT mode sets 4K, entering XY sets 2K, and leaving either sets 8K again. Other mode changes keep the depth, and nothing changes while the scope is stopped.
- The readout shows at most 12 frames and 38 characters per row.
- Hex shows at the top of the wave window (y=205) with ASCII below (y=195).
- If the line shows a dash, there is no usable signal. UART needs at least 3 samples per bit, so slow the timebase down until bits are wider.

First test: UART 9600 8N1 on channel A, send a short string, press PWR once. Use the UART settings table below for other rates.

## Test without hardware

    cd decoders
    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined decode.c test_decode.c -o t && ./t

    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined fft.c test_fft.c -lm -o tf && ./tf

    gcc -I. -o /tmp/tb test_baud.c decode.c -lm && /tmp/tb

    cd ../gcc/test
    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -Istubs -I../../decoders host_ui.c ../src/dec_ui.c ../../decoders/decode.c ../../decoders/fft.c -lm -o hu && ./hu

    gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -Istubs_xy host_xy.c ../src/xy.c -lm -o hx && ./hx

All five print `ok` or `all ok`. `test_baud.c` runs the bit-time fit on simulated frames at fractional baud rates.

## Known limits

- Unverified on hardware: I2C and SPI readouts.
- Bytes before the text (for example `55 F5` before `LA104UART`) are real frames: a saved capture of that signal (8192 samples, 13 samples per bit) holds them, preceded by about 78 bit times of low line. The decoder reads them correctly.
- UART at 460800 baud and above is not decodable (the real sample rate tops out at 1.25 MHz). A `FAST20=1` build samples 20 us/div at 2.48 MHz and decodes 460800, but not reliably. Above 460800 is out of reach.
- RAM is tight: see the Build section.
- SPI mode and word size are presets, not free settings. I2C uses 7-bit addresses only.
- A break is only shown when the line returns to idle inside the capture, and only next to at least one byte. No SPI chip select: the scope has two channels, both used by clock and data.
- The FFT runs at most once per 1.5 s (the same hold time as the text rows) and takes about 4 ms. That figure is an instruction count of `fft.c` built like the firmware, run in an emulator at 72 MHz, not a measurement on a DS202.

## Reference trees

- DS202 stock app source 1.37: Miniware forum release, imported at nieldk/DS202-APP-1.37
- Wildcat DS203 firmware: MotoMaxis/DS203-DSOQuad, WildcatV6.5

Once a UART, I2C or SPI decode produces data, acquisition stops so the result stays on screen. Press RUN to capture again.

The readout is a dark popup at the bottom of the waveform window, drawn through the stock popup layer (`OpenPop`, `Pop_STR6x8`), so the window repaint does not erase it. It shows the header (preset, baud or status), the decoded bytes in hex, their ASCII, and a strip of the captured signal zoomed to the decoded frames (I2C and SPI show A above B). The popup is not drawn while a stock dialog or the demo window is open; with the demo window the text is drawn directly on the screen instead.

## UART settings

Channel A, trigger NORM (or SNGL) on the start bit edge, level between the
idle and active levels, depth 8K (the default). The signal must swing at least 48 ADC counts.
The decoder needs at least 3 samples per bit; 4 to 10 is safest. Sample rate is
25 / (time per div) px, i.e. `fs = 25 / timebase`. Only 20 us/div and slower
are real sample rates. Faster timebases are interleaved, so there is no decode.

| Baud | Timebase | Sample rate | Samples per bit | Bytes per 8K capture |
|---|---|---|---|---|
| 1200 | 2 ms/div | 12.5 kHz | 10.4 | 78 |
| 2400 | 1 ms/div | 25 kHz | 10.4 | 78 |
| 4800 | 1 ms/div | 25 kHz | 5.2 | 156 |
| 9600 | 0.5 ms/div | 50 kHz | 5.2 | 156 |
| 14400 | 0.2 ms/div | 125 kHz | 8.7 | 94 |
| 19200 | 0.2 ms/div | 125 kHz | 6.5 | 124 |
| 38400 | 0.1 ms/div | 250 kHz | 6.5 | 124 |
| 57600 | 50 us/div | 500 kHz | 8.7 | 94 |
| 115200 | 50 us/div | 500 kHz | 4.3 | 188 |
| 230400 | 20 us/div | 1.25 MHz | 5.4 | 150 |
| 230400 (FAST20) | 20 us/div | 2.48 MHz | 10.8 | 76 |
| 460800 (FAST20) | 20 us/div | 2.48 MHz | 5.4 | 150 |

Higher rates in the same row range also work with the next faster timebase,
for example 9600 at 0.2 ms/div (13 samples per bit). 460800 and above need more
than 1.25 MHz and are not decodable, except with a `FAST20=1` build (see the Build
options): the two FAST20 rows above decode, but not reliably. With trigger NONE or SCAN the stock app
only captures 302 samples on timebases slower than step 11, so use NORM, AUTO
or SNGL for the slow rates. Pick the idle level on the DS202 trigger edge:
falling for an idle-high line, rising for idle-low.
