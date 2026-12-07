#include <stdio.h>
#include <math.h>
#include <string.h>
#include "decode.h"
static uint16_t s[4096];
/* quantised UART stream at spb_real samples per bit, random phase, idle high */
static int gen(const char *msg, double spb, double phase, int inv){ 
  int bits[200], nb=0;
  for (const char *c=msg;*c;c++){ bits[nb++]=0; for(int k=0;k<8;k++) bits[nb++]=(*c>>k)&1; bits[nb++]=1; }
  for (int i=0;i<4096;i++){ double t=(i-100+phase)/spb; int v=1; if(t>=0 && t<nb) v=bits[(int)t]; s[i]=(v^inv)?3000:1000; }
  return nb;
}
/* UART at fractional samples per bit, every phase, both polarities */
int main(void){ int fails = 0;
  double rates[]={9600,57600,115200,230400}; double fs[]={50e3,500e3,1.25e6};
  for(int r=0;r<4;r++) for(int f=0;f<3;f++){ double spb=fs[f]/rates[r]; if(spb<3) continue;
    int ok=0,tot=0; int nc=(int)(3500/(10*spb)); if(nc>9)nc=9; char msg[16]; strncpy(msg,"LA104UART",nc); msg[nc]=0;
    for(int ph=0;ph<20;ph++) for(int inv=0;inv<2;inv++){ dec_item_t o[16]; gen(msg,spb,ph*0.05*spb,inv);
      uint16_t sp=dec_autobit(s,4096,2000); uint16_t c=dec_uart(s,4096,2000,inv,sp,8,0,o,16); tot++;
      const char *w="LA104UART"; int good=(c==nc); for(int i=0;i<c&&good;i++) if(o[i].data!=(uint8_t)w[i]) good=0; ok+=good; }
    if (spb < 100 && ok != tot) { printf("FAIL baud %.0f fs %.0f ok %d/%d\n", rates[r], fs[f], ok, tot); fails++; } }
  puts(fails ? "FAILED" : "ok");
  return fails;
}
