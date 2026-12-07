/* Minimal stand-ins for the stock headers, host test only. */
#ifndef STOCK_H
#define STOCK_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef int16_t s16; typedef int32_t s32; typedef uint32_t u32;
#define BLK 0
#define YEL 1
#define PRN 0
#define PWR_POP 0x10
#define K_PWR 1
#define WIN_Depth 0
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
