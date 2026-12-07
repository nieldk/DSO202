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

extern void DispStr6x8(u16 x0, u16 y0, u8 Mode, u8 *Str);
extern void Wait_mS(u16 ms);
static u8 line;

static void mark(const char *n, char c)
{
  u8 s[41];
  u8 i = 0;
  s[i++] = c;
  s[i++] = ' ';
  while (*n && i < 40) s[i++] = *n++;
  s[i] = 0;
  SetColor(0x0000, 0xFFFF);
  DispStr6x8(4, 230 - 9 * line, PRN, s);
  if (line < 20) line++;
  Wait_mS(600);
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
  line = 0;
  mark("ClrScrn", '>');
}

/* main loop: first two passes only */
extern void Process(void), __DrawWindow(u8 *), Keys_Detect(void);
void __real_Process(void);
void dec_proc(u8 on);
void __wrap_Process(void) { static u8 n; if (n < 2) { n++; mark("Process", '<'); } dec_proc(1); __real_Process(); dec_proc(0); }
void __real___DrawWindow(u8 *p);
void __wrap___DrawWindow(u8 *p) { static u8 n; if (n < 2) { n++; mark("__DrawWindow", '<'); } __real___DrawWindow(p); }
