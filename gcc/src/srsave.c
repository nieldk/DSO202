/* Save_Csv replacement: a sigrok session file for PulseView, DATAnnn.SR.
   Zip with version, metadata and one float32 file per channel, in volts,
   stored without compression. Linked in through --wrap=Save_Csv. */
#include <string.h>
#include "Version.h"
#include "BIOS.h"
#include "Menu.h"
#include "Process.h"

/* FAT12.h pulls in a header this build does not have; declare what is used */
#define OK 0
#define FILE_RW_ERR 3
#define DISK_RW_ERR 4
u8 ProgFileSec(u8 *Buffer, u16 *Cluster);
u8 OpenFileWr(u8 *Buffer, u8 *FileName, u16 *Cluster, u32 *pDirAddr);
u8 CloseFile(u8 *Buffer, u32 Lenght, u16 *Cluster, u32 *pDirAddr);
void Make_Filename(s16 FileNum, u8 *FileName);
void PrintClk(u16 x0, u16 y0, u8 Phase);

extern u8 DiskBuf[];
extern void smooth_capture(void);
extern uc16 PSC[], ARR[];
extern s16 *KgA, *KgB;
extern u8 KindA, KindB, GainA, GainB;
extern uc8 GK[];

#define NENT 4
#define SR_CLK_X 264
#define SR_CLK_Y 2

static const u32 crctab[16] = {
    0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
    0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
    0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
static const u16 vdiv_mv[10] = { 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };

static u16 fk, fl;           /* fill in DiskBuf, sectors written */
static u16 *fcl;
static u32 off;              /* bytes of the file so far */

static u8 put(u8 c)
{
    DiskBuf[fk++] = c;
    off++;
    if (fk >= 4096) {
        if (ProgFileSec(DiskBuf, fcl) != OK)
            return 1;
        PrintClk(SR_CLK_X, SR_CLK_Y, (fl++ >> 1) & 3);
        fk = 0;
    }
    return 0;
}

static u8 le(u32 v, u8 n)
{
    u8 e = 0;

    while (n--) {
        e |= put((u8)v);
        v >>= 8;
    }
    return e;
}

static u32 crcb(u32 c, u8 b)
{
    c ^= b;
    c = (c >> 4) ^ crctab[c & 15];
    return (c >> 4) ^ crctab[c & 15];
}

static u8 local(const char *name, u8 fl8, u32 crc, u32 len)
{
    u8 e = 0;

    e |= le(0x04034B50, 4);
    e |= le(10, 2);
    e |= le(fl8, 2);             /* 8: crc and sizes follow the data */
    e |= le(0, 2);               /* stored */
    e |= le(0, 2);
    e |= le(0x21, 2);            /* 1980-01-01 */
    e |= le(crc, 4);
    e |= le(len, 4);
    e |= le(len, 4);
    e |= le(strlen(name), 2);
    e |= le(0, 2);
    while (*name)
        e |= put(*name++);
    return e;
}

static u8 central(const char *name, u8 fl8, u32 crc, u32 len, u32 at)
{
    u8 e = 0;

    e |= le(0x02014B50, 4);
    e |= le(20, 2);
    e |= le(10, 2);
    e |= le(fl8, 2);
    e |= le(0, 2);
    e |= le(0, 2);
    e |= le(0x21, 2);
    e |= le(crc, 4);
    e |= le(len, 4);
    e |= le(len, 4);
    e |= le(strlen(name), 2);
    e |= le(0, 2);
    e |= le(0, 2);
    e |= le(0, 2);
    e |= le(0, 2);
    e |= le(0, 4);
    e |= le(at, 4);
    while (*name)
        e |= put(*name++);
    return e;
}

/* IEEE 754 single from microvolts, by integer maths (the build is soft float) */
static u32 fbits(s32 uv)
{
    u64 q;
    u32 m, mant;
    u8 p;

    if (!uv)
        return 0;
    m = uv < 0 ? -uv : uv;
    q = ((u64)m << 32) / 1000000;
    if (!q)
        return 0;
    p = 63 - __builtin_clzll(q);
    mant = p >= 23 ? q >> (p - 23) : q << (23 - p);
    return (uv < 0 ? 0x80000000UL : 0) | ((u32)(p + 95) << 23) | (mant & 0x7FFFFF);
}

static u32 volts(const u16 *s, u16 i, s32 k, u16 mv)
{
    s32 q8 = (((s32)s[i] - 2048) * k) >> 4;     /* 1/256 screen pixel */

    return fbits((s32)(((long long)q8 * mv * 5) >> 5)); /* 25 px per division */
}

static u32 num(char *d, u32 v)
{
    char t[10];
    u8 n = 0, i;

    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    for (i = 0; i < n; i++)
        d[i] = t[n - 1 - i];
    d[n] = 0;
    return n;
}

/* metadata text; with w = 0 only crc and length are computed */
static u8 meta(u8 w, u32 rate, u32 *crc, u32 *len)
{
    char r[12];
    const char *part[3] = {
        "[global]\nsigrok version=0.5.2\n\n[device 1]\nsamplerate=", r,
        "\ntotal analog=2\nanalog1=CH1\nanalog2=CH2\n" };
    u8 i, e = 0;
    const char *s;

    num(r, rate);
    *crc = 0xFFFFFFFF;
    *len = 0;
    for (i = 0; i < 3; i++)
        for (s = part[i]; *s; s++) {
            *crc = crcb(*crc, *s);
            (*len)++;
            if (w)
                e |= put(*s);
        }
    *crc = ~*crc;
    return e;
}

static u8 save(s16 no)
{
    u8 name[12] = "DATA    SR ";
    u16 cl[3];
    u32 da[1];
    s32 k[2], i, c;
    u16 mv[2], n = DEPTH[PopMenu1_Value[WIN_Depth]], tb = PopMenu1_Value[TIM_Base];
    const u16 *s[2] = { Smpl, Smpl + 8192 };
    u32 rate, mcrc, mlen, dlen, crc[2], at[NENT], cd, len;
    u8 ch, e = 0;

    if (tb > 11 && (PopMenu1_Value[TRI_Sync] == NONE || PopMenu1_Value[TRI_Sync] == SCAN))
        n = 300;                 /* the stock slow scan window */
    k[0] = (KgA[KindA] * 4) / GK[GainA + 5 * KindA];
    k[1] = (KgB[KindB] * 4) / GK[GainB + 5 * KindB];
    mv[0] = vdiv_mv[PopMenu1_Value[CH1_Vol]] * (PopMenu1_Value[CH1_Probe] ? 10 : 1);
    mv[1] = vdiv_mv[PopMenu1_Value[CH2_Vol]] * (PopMenu1_Value[CH2_Probe] ? 10 : 1);
    rate = 144000000UL / ((u32)PSC[tb] * ARR[tb]);   /* as dec_ui.c */
    dlen = (u32)n * 4;

    Make_Filename(no, name);
    memset(DiskBuf, 0, 4096);
    if (OpenFileWr(DiskBuf, name, cl, da) != OK)
        return DISK_RW_ERR;
    fk = fl = 0;
    fcl = cl;
    off = 0;

    smooth_capture();            /* a capture that just finished is smoothed first */
    at[0] = off;
    e |= local("version", 0, 0x1AD5BE0D, 1);   /* CRC of "2" */
    e |= put('2');
    meta(0, rate, &mcrc, &mlen);
    at[1] = off;
    e |= local("metadata", 0, mcrc, mlen);
    e |= meta(1, rate, &mcrc, &mlen);
    for (ch = 0; ch < 2 && !e; ch++) {
        at[2 + ch] = off;
        e |= local(ch ? "analog-1-2-1" : "analog-1-1-1", 8, 0, 0);
        c = 0xFFFFFFFF;          /* crc of the bytes as written */
        for (i = 0; i < n && !e; i++) {
            u32 f = volts(s[ch], i, k[ch], mv[ch]);

            c = crcb(c, f);
            c = crcb(c, f >> 8);
            c = crcb(c, f >> 16);
            c = crcb(c, f >> 24);
            e |= le(f, 4);
        }
        crc[ch] = ~c;
        e |= le(0x08074B50, 4);  /* data descriptor */
        e |= le(crc[ch], 4);
        e |= le(dlen, 4);
        e |= le(dlen, 4);
    }
    cd = off;
    e |= central("version", 0, 0x1AD5BE0D, 1, at[0]);
    e |= central("metadata", 0, mcrc, mlen, at[1]);
    e |= central("analog-1-1-1", 8, crc[0], dlen, at[2]);
    e |= central("analog-1-2-1", 8, crc[1], dlen, at[3]);
    i = off - cd;
    e |= le(0x06054B50, 4);
    e |= le(0, 2);
    e |= le(0, 2);
    e |= le(NENT, 2);
    e |= le(NENT, 2);
    e |= le(i, 4);
    e |= le(cd, 4);
    e |= le(0, 2);
    if (e)
        return FILE_RW_ERR;

    len = off;                   /* exact length, the padding stays outside */
    if (fk) {
        memset(&DiskBuf[fk], 0, 4096 - fk);
        fk = 0;
        if (ProgFileSec(DiskBuf, cl) != OK)
            return FILE_RW_ERR;
        PrintClk(SR_CLK_X, SR_CLK_Y, (fl++ >> 1) & 3);
    }
    if (CloseFile(DiskBuf, len, cl, da) != OK)
        return DISK_RW_ERR;
    if (PopMenu3_Value[SAVE_Csv] < 99)
        PopMenu3_Value[SAVE_Csv]++;
    return OK;
}

void __USB_Port(u8 NewState);

u8 __wrap_Save_Csv(s16 FileNo)
{
    u8 r;

#ifdef USBSAVE_ON
    __USB_Port(DISABLE);
    __Ctrl(DELAYmS, 200);
#endif
    r = save(FileNo);
#ifdef USBSAVE_ON
    __USB_Port(ENABLE);
#endif
    return r;
}
