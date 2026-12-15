#include "Vuart_tx.h"
#include <cstdlib>
#include <cstdio>
static Vuart_tx d;
static void tick(){d.clk=0;d.eval();d.clk=1;d.eval();}
static void ck(bool b){if(!b)std::abort();}
int main(){
 d.rst=1;tick();d.rst=0;ck(d.tx&&!d.busy);
 d.commit=1; d.opcode=0x10;d.value=0;tick();ck(d.tx&&!d.busy);
 for(int x=0;x<256;x++){
  d.commit=1;d.opcode=0x30;d.value=x;tick();
  for(int b=0;b<10;b++){
   int want=(b==0?0:(b==9?1:((x>>(b-1))&1)));
   for(int cyc=0;cyc<1667;cyc++){
    ck(d.busy&&d.tx==want);
    d.commit=1;d.opcode=0x30;d.value=x^255;tick();
   }
  }
  ck(!d.busy&&d.tx);d.commit=0;tick();ck(!d.busy&&d.tx);
 }
 for (int b=0;b<10;b++){
  d.opcode=0x30;d.value=0;d.commit=1;tick();d.commit=0;
  for(int i=0;i<b*1667+123;i++)tick();
  d.rst=1;tick();ck(d.tx&&!d.busy);d.rst=0;tick();ck(d.tx&&!d.busy);
 }
 puts("256 values x 10 bits x 1667 clocks; 10 reset phases; hostile busy offers dropped; irrelevant opcode ignored");
}
