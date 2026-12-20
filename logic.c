/* Internal LCOUT only. No PPS outputs or power stage. Check each mux on silicon.
   Hypothesis DS1/2/3=4 selects A/D/F, mode 2 four-input AND.
   Guard against treating DFP field presence as proof of the data source. */
#include <xc.h>
#include <stdint.h>
#if !defined(__dsPIC33AK512MPS512__) || !defined(LOGIC_FIXTURE) || (APP!=6 && APP!=7)
#error "AK isolated logic only"
#endif
volatile uint32_t status;
#define CELL(n,g,inv) do { CLC##n##CON=0; CLC##n##SEL=0x444; \
 CLC##n##GLS=(g); CLC##n##CON=0x8002u|((uint32_t)(inv)<<16); \
 if(CLC##n##SEL!=0x444 || CLC##n##GLS!=(g) || !CLC##n##CONbits.ON)return 0; }while(0)
static int setup(void){
 TRISE|=7; ANSELE&=~3u;
 RPCONbits.IOLOCK=0;
 _CLCINAR=65; _CLCINDR=66; _CLCINFR=67;
 RPCONbits.IOLOCK=1;
 if(_CLCINAR!=65||_CLCINDR!=66||_CLCINFR!=67)return 0;
#if APP==6
 /* vote = (A+B)(A+C)(B+C) */
 CELL(1,0x0028220au,8);
#else
 /* U+,U-,V+,V-,W+,W- hypotheses. Logic observations only. */
 CELL(1,0x0402u,12); CELL(2,0x0801u,12);
 CELL(3,0x0120u,12); CELL(4,0x0210u,12);
 CELL(5,0x1008u,12); CELL(6,0x2004u,12);
#endif
 return 1;
}
int main(void){
 status=(setup()?0x600d0000u:0xdead0000u)+APP;
 for(;;)__asm__ volatile("pwrsav #1");
}
