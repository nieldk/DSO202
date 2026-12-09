/* Minimal stand-ins for the stock headers, host test only. */
#ifndef STOCK_H
#define STOCK_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef int16_t s16; typedef int32_t s32; typedef uint32_t u32;
#define BLK 0
#define YEL 1
#define PRN 0
#define PWR_POP 0x10
#define LIST_POP 0x02
#define DAILOG_POP 0x04
#define DEMO_POP 0x08
#define MENU_POP 0x20
#define FILE_POP 0x40
#define COVER 1
#define SHOW 0
#define P_HID 1
#define DAR 15
#define WHT 0xFFFF
enum { POPF = 3, PXx1, PWx1, PYx2, PHx2 };
extern u16 *ParamTab;
void PopColor(u16 b, u16 f);
void OpenPop(u8 x, u8 y, u8 h, u8 w, u8 mode);
void Pop_STR6x8(u16 x, u16 y, u8 mode, u8 *s);
void PopPixel(u8 c);
#define K_PWR 1
#define K_UP 0x08
#define K_DOWN 0x10
#define K_LEFT 0x20
#define K_RIGHT 0x40
#define WIN_Posi 4
#define WIN_Depth 0
#define WIN_T0 5
#define TIM_Base 1
typedef const uint16_t uc16;
extern uc16 PSC[], ARR[];
extern s32 PmaxA, PminA, PmaxB, PminB, PvppA, PvppB;
extern s16 PopMenu1_Value[];
extern const uint16_t DEPTH[];
extern u8 PopType;
extern u16 KeyIn;
struct dma { uint32_t CNDTR; };
extern struct dma *DMA_CH_A;
void SetColor(u16 b, u16 f);
void Beep(u16 ms);
#endif
