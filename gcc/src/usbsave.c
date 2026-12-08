/* Disconnect the USB port while the app writes to the disk. The stock
   Save_Bmp and Save_Svg already do; the parameter, DAT, BUF and CSV saves do
   not, and a PC that has the disk mounted can overwrite the new files with its
   old copy of the FAT. Linked in through --wrap. */
#include "Version.h"
#include "BIOS.h"

void __USB_Port(u8 NewState);

#define OFF() do { __USB_Port(DISABLE); __Ctrl(DELAYmS, 200); } while(0)
#define ON()  __USB_Port(ENABLE)

#define GUARD(ret, name, decl, args)                          \
    extern ret __real_##name decl;                            \
    ret __wrap_##name decl                                    \
    {                                                         \
        ret r;                                                \
                                                              \
        OFF();                                                \
        r = __real_##name args;                               \
        ON();                                                 \
        return r;                                             \
    }

extern u8 __real_Save_Param(void);
extern u8 __real_Load_Param(void);

static u8 booted;

/* Boot: Load_Param runs while the PC is still reading the disk, and Main.c
   ignores its result, so a failed read gives factory settings. Read with the
   port off and retry.
   First boot of new firmware: Main.c restores the defaults and saves them,
   which would overwrite the stored settings. Skip that save; the defaults
   stay in RAM and Load_Param replaces them when a .PAR exists. */
u8 __wrap_Load_Param(void)
{
    u8 r, n = 0;

    booted = 1;
    OFF();
    while((r = __real_Load_Param()) != 0 && ++n < 4)
        __Ctrl(DELAYmS, 50);
    ON();
    return r;
}

u8 __wrap_Save_Param(void)
{
    u8 r;

#ifdef KEEPPAR_ON
    if(!booted) return 0;
#endif
    OFF();
    r = __real_Save_Param();
    ON();
    return r;
}

GUARD(u8, Save_One_Param, (u8 page, u8 num), (page, num))
GUARD(u8, Save_Dat, (s16 no), (no))
GUARD(u8, Save_Buf, (s16 no), (no))
#ifndef SRSAVE_ON
GUARD(u8, Save_Csv, (s16 no), (no))
#endif
