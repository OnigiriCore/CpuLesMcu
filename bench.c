/* dsPIC33AK512MPS512 TQFP128, isolated inputs only. Reset before use.
   1 encoder, 2 capture, 3 digital sampler, 4 reference intervals, 5 phase. */
#include <xc.h>
#include <stdint.h>
#if !defined(__dsPIC33AK512MPS512__) || !defined(LOGIC_FIXTURE) || APP<1 || APP>5
#error "Select one AK512 isolated bench"
#endif
volatile uint32_t status;
#if APP!=1
volatile uint32_t samples[2][1024] __attribute__((aligned(16)));
#define RECORD(i,event,reg) do { \
 DMA##i##CH=0; DMA##i##SEL=(event); DMA##i##SRC=(uintptr_t)&reg; \
 DMA##i##DST=(uintptr_t)samples[i]; DMA##i##CNT=1024; \
 DMA##i##CLR=0; DMA##i##SET=0; DMA##i##INV=0; \
 DMA##i##CHbits.SIZE=2; DMA##i##CHbits.DAMODE=1; \
 DMA##i##CHbits.TRMODE=0; DMA##i##CHbits.CHEN=1; \
 if(!DMA##i##CHbits.CHEN || DMA##i##CNT!=1024 || DMA##i##SEL!=(event))return 0; \
} while(0)
#else
#define MAP(n,p) do{_QEIA##n##R=p; _QEIB##n##R=(p)+1;}while(0)
#define START(n,p) do{if(_QEIA##n##R!=(p)||_QEIB##n##R!=(p)+1)return 0; \
 QEI##n##CON=0; QEI##n##IOC=0; POS##n##CNT=0; QEI##n##CONbits.ON=1; \
 if(!QEI##n##CONbits.ON)return 0;}while(0)
#endif
static int start(void){
 TRISE|=255; ANSELE&=~3u;
 RPCONbits.IOLOCK=0;
#if APP==1
 MAP(1,65); MAP(2,67); MAP(3,69); MAP(4,71);
 RPCONbits.IOLOCK=1;
 START(1,65); START(2,67); START(3,69); START(4,71);
#else
 TRISF|=0xc0; _INT1R=88; _INT2R=APP==5?87:88;
 RPCONbits.IOLOCK=1;
 if(_INT1R!=88||_INT2R!=(APP==5?87:88)||DMACONbits.ON)return 0;
 _INT1IE=_INT2IE=0; _INT1EP=0; _INT2EP=APP==2;
 _INT1IF=_INT2IF=0;
 T1CON=0; PR1=65535; TMR1=0;
 DMACON=0; DMACONbits.ON=1;
 DMALOW=(uintptr_t)samples; DMAHIGH=(uintptr_t)samples+sizeof samples-1;
#if APP==3
 RECORD(0,1,PORTE);
#else
 RECORD(0,1,TMR1);
#if APP==2 || APP==5
 RECORD(1,2,TMR1);
#endif
 T1CONbits.ON=1;
#endif
#endif
 return 1;
}
int main(void){
 status=0;
 if(start())status=0x600d0000u+APP;
 else {DMACONbits.ON=0;status=0xdead0000u+APP;}
 for(;;)__asm__ volatile("pwrsav #1");
}
