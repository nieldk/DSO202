#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef int16_t s16;
#define GRY 0x7BEF
#define DAR 0x39E7
#define BLK 0
#define GRN 0x07E0
#define YEL 0x07FF
#define PRN 0
extern s16 *KgA, *KgB; extern const uint8_t GK[]; extern u8 KindA, KindB, GainA, GainB;
void __SetPosi(u16 x, u16 y); void __SetPixel(u16 c); void Clr_WaveWin(u16 c); void SetColor(u16 b, u16 f);
