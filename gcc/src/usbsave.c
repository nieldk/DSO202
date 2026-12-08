/* Disconnect the USB port while the app writes to the disk. The stock
   Save_Bmp and Save_Svg already do; the parameter, DAT, BUF and CSV saves do
   not, and a PC that has the disk mounted can overwrite the new files with its
   old copy of the FAT. Linked in through --wrap. */
#include "Version.h"

void __USB_Port(u8 NewState);

#define GUARD(ret, name, decl, args)                          \
    extern ret __real_##name decl;                            \
    ret __wrap_##name decl                                    \
    {                                                         \
        ret r;                                                \
                                                              \
        __USB_Port(DISABLE);                                  \
        r = __real_##name args;                               \
        __USB_Port(ENABLE);                                   \
        return r;                                             \
    }

GUARD(u8, Save_Param, (void), ())
GUARD(u8, Save_One_Param, (u8 page, u8 num), (page, num))
GUARD(u8, Save_Dat, (s16 no), (no))
GUARD(u8, Save_Buf, (s16 no), (no))
#ifndef SRSAVE_ON
GUARD(u8, Save_Csv, (s16 no), (no))
#endif
