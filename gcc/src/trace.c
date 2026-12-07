/* Boot progress marker for hardware bisecting (make TRACE=1).
   Prints the name of each main() step in the bottom left corner,
   "<" before the call and ">" after it. Linked in with --wrap. */
#include "Version.h"
#include "Draw.h"
#include "Process.h"
#include "Menu.h"

extern void Read_CalFlag(void), Zero_Align(void), Read_Kpg(void);
extern void Show_Title(void), Show_Menu(void), Update_Proc_All(void);
extern void Update_Label(void), Battery_Show(void), ClrScrn(u16);
extern u8 Save_Kpg(void), Load_Param(void);

static void mark(const char *n, char c)
{
  u8 s[41];
  u8 i = 0;
  s[i++] = c;
  s[i++] = ' ';
  while (*n && i < 40) s[i++] = *n++;
  while (i < 40) s[i++] = ' ';
  s[40] = 0;
  SetColor(0x0000, 0xFFFF);
  DispStr(8, 20, PRN, s);
}

#define WRAP_V(f) void __real_##f(void); void __wrap_##f(void) \
  { mark(#f, '<'); __real_##f(); mark(#f, '>'); }
#define WRAP_B(f) u8 __real_##f(void); u8 __wrap_##f(void) \
  { u8 r; mark(#f, '<'); r = __real_##f(); mark(#f, '>'); return r; }

WRAP_V(Read_CalFlag)
WRAP_V(Zero_Align)
WRAP_B(Save_Kpg)
WRAP_V(Read_Kpg)
WRAP_B(Load_Param)
WRAP_V(Show_Title)
WRAP_V(Show_Menu)
WRAP_V(Update_Proc_All)
WRAP_V(Update_Label)
WRAP_V(Battery_Show)

void __real_ClrScrn(u16 c);
void __wrap_ClrScrn(u16 c)
{
  mark("ClrScrn", '<');
  __real_ClrScrn(c);
  mark("ClrScrn", '>');
}
