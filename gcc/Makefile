# GCC build of the stock DS202 APP 1.37 (arm-none-eabi-gcc)
# SRC: local checkout of nieldk/DS202-APP-1.37
ifneq ($(MAKECMDGOALS),clean)
ifndef SRC
$(error set SRC to the DS202-APP-1.37 directory)
endif
endif
# SLOT=A: APP1 image at 0x08008000, spans into the APP2 area (build/). SLOT=B: APP2 image at 0x08020000, the stock APP2 variant with
# settings in <serial>.PA2 (build/b/). `make` without SLOT builds both. Copies: build/ds202app_APP1.hex and build/ds202app_APP2.hex
SLOT ?=
ifeq ($(SLOT),B)
BUILD := build/b
APPNO := 2
ROM_ORG := 0x08020000
ROM_LEN := 0x1D000
else
BUILD := build
APPNO := 1
ROM_ORG := 0x08008000
ROM_LEN := 0x35000
endif
POPUP ?= 1
# Default capture depth index: 0=1K 1=2K 2=4K 3=8K
DEPTH_IDX ?= 3
# FAST20=1: experimental, 20 us/div samples at 2.48 MHz (stock 1.24 MHz)
FAST20 ?= 0
# STYLE=1: stock menus, popups and dialogs get the dark look of the decoder popup
STYLE ?= 1
# RUNS=1 shows the first run lengths next to the baud
RUNS ?= 1
GEN := $(BUILD)/gen
CC  := arm-none-eabi-gcc
ARCH := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
CFLAGS := $(ARCH) -std=gnu11 -Os -fno-ipa-ra -fno-inline -fno-ipa-cp -fno-ipa-sra -ffunction-sections -fdata-sections -finput-charset=latin1 -w \
  -DPOPUP=$(POPUP) -DAPPNO=$(APPNO) $(if $(filter 1,$(RUNS)),-DRUNS_HEAD) -DSTM32F30X -DUSE_STDPERIPH_DRIVER -I$(GEN)/inc_shim -I../decoders \
  -iquote $(SRC)/ALL/Src -I$(SRC)/ALL/Inc -I$(SRC)/ALL/Src -I$(SRC)/Libraries/CMSIS/Device/Include \
  -I$(SRC)/Libraries/CMSIS/Device -I$(SRC)/Libraries/CMSIS/Device/STM32F30x/Include \
  -I$(SRC)/Libraries/STM32F30x_StdPeriph_Driver/inc \
  -I$(SRC)/Libraries/STM32_USB-FS-Device_Driver/inc
READOUT ?= 1
ifeq ($(READOUT),1)
RO_C := $(abspath ../decoders/decode.c) $(abspath ../decoders/fft.c) $(abspath src/dec_ui.c) $(abspath src/about.c) $(abspath src/product.c) $(abspath src/smooth.c) $(abspath src/xy.c)
WRAP := -Wl,--wrap=Keys_Detect -Wl,--wrap=ADC_Start -Wl,--wrap=Process -Wl,--wrap=Open_Bmp -Wl,--wrap=Product_Pop -Wl,--wrap=List_Pop -Wl,--wrap=__DrawWindow
# SRSAVE=0 keeps the stock .CSV save instead of the PulseView .SR file
SRSAVE ?= 1
ifeq ($(SRSAVE),1)
RO_C += $(abspath src/srsave.c)
WRAP += -Wl,--wrap=Save_Csv
endif
# USBSAVE=0 leaves the USB port connected while parameters, DAT, BUF and CSV/SR are saved
USBSAVE ?= 1
# KEEPPAR=0 lets the first boot after flashing reset the saved settings (stock)
KEEPPAR ?= 1
ifeq ($(USBSAVE),1)
ifeq ($(KEEPPAR),1)
CFLAGS += -DKEEPPAR_ON
endif
RO_C += $(abspath src/usbsave.c)
WRAP += -Wl,--wrap=Save_Param -Wl,--wrap=Load_Param -Wl,--wrap=Save_One_Param -Wl,--wrap=Save_Dat -Wl,--wrap=Save_Buf
ifneq ($(SRSAVE),1)
WRAP += -Wl,--wrap=Save_Csv
else
CFLAGS += -DSRSAVE_ON -DUSBSAVE_ON
endif
endif
# QUIET=0 keeps the key click beep
QUIET ?= 1
ifeq ($(QUIET),1)
CFLAGS += -DQUIET_KEYS
WRAP += -Wl,--wrap=Beep
endif
# NOISE=n: n passes of a 1-2-1 smoothing filter on each capture, 0 = off
NOISE ?= 1
CFLAGS += -DNOISE_PASSES=$(NOISE)
FAULT ?= 1
ifeq ($(FAULT),1)
CFLAGS += -DFAULT_SHOW
endif
endif
TRACE ?= 0
ifeq ($(TRACE),1)
CFLAGS += -DTRACE_BUILD
RO_C += $(abspath src/trace.c)
WRAP += $(foreach f,Read_CalFlag Zero_Align Save_Kpg Read_Kpg Load_Param ClrScrn Show_Title Show_Menu Update_Proc_All Update_Label Battery_Show Process __DrawWindow,-Wl,--wrap=$(f))
endif
GENDRAW := $(or $(filter 1,$(STYLE)),$(filter B,$(SLOT)))
APP_C := $(filter-out %LCD_9341_Drv.c %LCD_7781_Drv.c %/Menu.c $(if $(filter 1,$(FAST20)),%/Process.c) $(if $(GENDRAW),%/Draw.c) $(if $(filter B,$(SLOT)),%/Main.c %/Files.c),$(wildcard $(SRC)/ALL/Src/*.c)) $(GEN)/Menu.c $(if $(filter 1,$(FAST20)),$(GEN)/Process.c) $(if $(GENDRAW),$(GEN)/Draw.c) $(if $(filter B,$(SLOT)),$(GEN)/Main.c $(GEN)/Files.c)
LIB_C := $(wildcard $(SRC)/Libraries/STM32F30x_StdPeriph_Driver/src/*.c) \
         $(wildcard $(SRC)/Libraries/STM32_USB-FS-Device_Driver/src/*.c) \
         $(SRC)/Libraries/CMSIS/Device/STM32F30x/Source/system_stm32f30x.c \
         $(RO_C)
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(notdir $(APP_C) $(LIB_C)))
ASMS := $(GEN)/Display.o $(GEN)/startup.o $(GEN)/dfu_bios.o
vpath %.c $(dir $(APP_C) $(LIB_C))

ifeq ($(SLOT),)
all:
	$(MAKE) SLOT=A
	$(MAKE) SLOT=B
else
all: $(BUILD)/ds202app.elf $(BUILD)/ds202app.hex
endif

# regenerate build/gen when SRC changes
$(GEN)/.src: FORCE
	@mkdir -p $(GEN)
	@echo '$(SRC) $(SLOT) $(FAULT) $(DEPTH_IDX) $(FAST20) $(STYLE) $(SRSAVE) $(CFLAGS) $(WRAP) '$$(cksum < scripts/prepare.py) | cmp -s - $@ || { rm -f $(GEN)/.stamp; echo '$(SRC) $(SLOT) $(FAULT) $(DEPTH_IDX) $(FAST20) $(STYLE) $(SRSAVE) $(CFLAGS) $(WRAP) '$$(cksum < scripts/prepare.py) > $@; }
FORCE:
$(GEN)/.stamp: $(GEN)/.src
	mkdir -p $(GEN)
	SLOT=$(SLOT) FAULT=$(FAULT) DEPTH_IDX=$(DEPTH_IDX) FAST20=$(FAST20) STYLE=$(STYLE) SRSAVE=$(SRSAVE) python3 -I scripts/prepare.py $(SRC) $(GEN)
	touch $@
$(GEN)/%.o: $(GEN)/%.S $(GEN)/.stamp
	$(CC) $(ARCH) -c $< -o $@
$(GEN)/Display.S $(GEN)/startup.S $(GEN)/dfu_bios.S $(GEN)/Menu.c $(GEN)/Process.c $(GEN)/Draw.c $(GEN)/Main.c $(GEN)/Files.c: $(GEN)/.stamp
$(BUILD)/%.o: %.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
# Menu.c is generated (depth default), so the stock copy must not be used
$(BUILD)/Menu.o: $(GEN)/Menu.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
ifeq ($(SLOT),B)
$(BUILD)/Main.o: $(GEN)/Main.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/Files.o: $(GEN)/Files.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
endif
ifneq ($(GENDRAW),)
$(BUILD)/Draw.o: $(GEN)/Draw.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
endif
ifeq ($(FAST20),1)
$(BUILD)/Process.o: $(GEN)/Process.c $(GEN)/.stamp
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
endif
$(BUILD)/ds202.ld: ds202.ld FORCE
	@mkdir -p $(BUILD)
	sed 's/ORIGIN = 0x08008000, LENGTH = 0x35000/ORIGIN = $(ROM_ORG), LENGTH = $(ROM_LEN)/' $< | cmp -s - $@ || sed 's/ORIGIN = 0x08008000, LENGTH = 0x35000/ORIGIN = $(ROM_ORG), LENGTH = $(ROM_LEN)/' $< > $@
$(BUILD)/ds202app.elf: $(OBJS) $(ASMS) $(BUILD)/ds202.ld
	$(CC) $(ARCH) -nostartfiles --specs=nano.specs -Wl,--gc-sections \
	  $(WRAP) -Wl,-Map,$(BUILD)/ds202app.map -T $(BUILD)/ds202.ld $(OBJS) $(ASMS) \
	  $(SRC)/ALL/Src/Ident.o -lc -lgcc -lnosys -o $@
	arm-none-eabi-size $@
$(BUILD)/ds202app.hex: $(BUILD)/ds202app.elf
	arm-none-eabi-objcopy -O ihex $< $@
	cp $@ build/ds202app_APP$(APPNO).hex
clean:
	rm -rf build
.PHONY: all clean FORCE
