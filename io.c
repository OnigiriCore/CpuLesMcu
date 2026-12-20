/* dsPIC33AK512MPS512 TQFP128, input-only except RF3 SPI SDO.
   APP 1 Snapshot85, 2 Turbo, 3 Sync5, 4 Filter5, 5 Max26 (debug only). */
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#if !defined(__dsPIC33AK512MPS512__) || !defined(LOGIC_FIXTURE) || APP<1 || APP>5
#error "Read BENTO.md. Isolated logic probes only."
#endif
#pragma config JTAGEN = OFF
#pragma config WDTEN = SW
volatile uint32_t status;
#define WAIT(c) do {unsigned guard=200000;while(!(c))if(!--guard)return false;}while(0)
#if APP!=5
enum {N=APP==1?38:APP==2?6:5};
static volatile struct {uint32_t rx, data[N+1];} buf;
#define CH(n,trig,src,dst,len,si,di,mode,irq) do { \
    _DMA##n##IE=0; _DMA##n##IF=0; DMA##n##CH=0; \
    DMA##n##SEL=(trig); DMA##n##SRC=(uintptr_t)(src); \
    DMA##n##DST=(uintptr_t)(dst); DMA##n##CNT=(len); \
    DMA##n##CLR=0; DMA##n##SET=0; DMA##n##INV=0; \
    DMA##n##CHbits.SIZE=2; DMA##n##CHbits.SAMODE=(si); \
    DMA##n##CHbits.DAMODE=(di); DMA##n##CHbits.TRMODE=(mode); \
    DMA##n##CHbits.RELOADS=1; DMA##n##CHbits.RELOADD=((n)!=7); \
    DMA##n##CHbits.RELOADC=1; DMA##n##CHbits.DONEEN=(irq); \
    DMA##n##CHbits.CHEN=1; \
} while(0)

#endif
#if APP>=3
#define INPUT(a,c,p) do { AD##a##CH##c##CON1=0; AD##a##CH##c##CON2=0; \
 AD##a##CH##c##CON1bits.PINSEL=p; AD##a##CH##c##CON1bits.SAMC=31; \
 AD##a##CH##c##CON1bits.TRG1SRC=31; \
 if(APP==4){AD##a##CH##c##CON1bits.MODE=3;AD##a##CH##c##CON1bits.ACCNUM=1; \
 AD##a##CH##c##CON2bits.ACCBRST=1;} \
 if(AD##a##CH##c##CON1bits.PINSEL!=p || AD##a##CH##c##CON1bits.TRG1SRC!=31)return false; }while(0)
#define START(a) do{AD##a##CONbits.ON=1;WAIT(AD##a##CONbits.ADRDY);}while(0)
static bool analog(void){
 CLK6CONbits.ON=1; WAIT(CLK6CONbits.CLKRDY);
 ANSELA=0xa4; ANSELB=0x11;
 INPUT(1,0,0); INPUT(2,0,0); INPUT(3,0,0); INPUT(4,0,0); INPUT(5,0,0);
#if APP==5
 ANSELA=0xfff; ANSELB=0xa7ff; ANSELF|=1;
 INPUT(1,1,1);INPUT(1,2,2);INPUT(1,3,3);INPUT(1,4,4);
 INPUT(2,1,1);INPUT(2,2,2);INPUT(2,3,3);INPUT(2,4,4);INPUT(2,5,5);
 INPUT(3,1,1);INPUT(3,2,2);INPUT(3,3,3);INPUT(3,4,4);INPUT(3,5,5);
 INPUT(4,1,1);INPUT(4,2,2);INPUT(4,3,3);INPUT(4,4,4);
 INPUT(5,1,1);INPUT(5,2,2);INPUT(5,3,3);
#endif
 START(1);START(2);START(3);START(4);START(5);
 return true;
}
#endif
static bool setup(void){
 TRISA=TRISB=TRISC=TRISD=TRISE=TRISF=TRISG=TRISH=0xffff;
 ANSELA=ANSELB=ANSELE=ANSELF=0;
 if(PORTF&128)return false;
 RPCONbits.IOLOCK=0;
#if APP>=3
 _ADTRG31R=88;
#else
 _INT1R=88; _INT1IE=0; _INT1EP=0; _INT1IF=0;
#endif
#if APP!=5
 _SDI1R=81;_SCK1R=82;_SS1R=83;_RP84R=_RPOUT_SDO1;
#endif
 RPCONbits.IOLOCK=1;
#if APP>=3
 if(_ADTRG31R!=88 || !analog())return false;
#else
 if(_INT1R!=88)return false;
#endif
#if APP!=5
 if(_SDI1R!=81||_SCK1R!=82||_SS1R!=83||_RP84R!=25||(PORTF&0x86)!=4)return false;
 SPI1CON1=_SPI1CON1_SSEN_MASK|_SPI1CON1_CKE_MASK|_SPI1CON1_MODE32_MASK;
 SPI1IMSK=_SPI1IMSK_SPIRBFEN_MASK; _SPI1RXIE=0;_SPI1RXIF=0;
 DMACON=0; DMACONbits.ON=1;
 DMALOW=(uintptr_t)&buf; DMAHIGH=(uintptr_t)&buf+sizeof buf-1;
 buf.data[N]=0xb37a0000u+APP;
 CH(0,6,&SPI1BUF,&buf.rx,1,0,0,1,1);
 CH(1,89,buf.data,&SPI1BUF,N+1,1,0,1,0);
#if APP==1
 if((uintptr_t)&TRISH-(uintptr_t)&PORTA!=148)return false;
 CH(2,1,&PORTA,buf.data,38,1,1,3,0);
#elif APP==2
 CH(2,1,&PORTA,buf.data,1,0,0,1,0);
 CH(3,1,&PORTB,buf.data+1,1,0,0,1,0);
 CH(4,1,&PORTC,buf.data+2,1,0,0,1,0);
 CH(5,1,&PORTD,buf.data+3,1,0,0,1,0);
 CH(6,1,&PORTE,buf.data+4,1,0,0,1,0);
 CH(7,1,&PORTF,buf.data+5,1,0,0,1,0);
#else
 CH(2,47,&AD1CH0DATA,buf.data,1,0,0,1,0);
 CH(3,53,&AD2CH0DATA,buf.data+1,1,0,0,1,0);
 CH(4,59,&AD3CH0DATA,buf.data+2,1,0,0,1,0);
 CH(5,65,&AD4CH0DATA,buf.data+3,1,0,0,1,0);
 CH(6,72,&AD5CH0DATA,buf.data+4,1,0,0,1,0);
#endif
 if(!DMA0CHbits.CHEN||!DMA1CHbits.CHEN||!DMA2CHbits.CHEN)return false;
 _TRISF3=0;SPI1CON1bits.ON=1;SPI1BUF=buf.data[N];
 if(!SPI1CON1bits.ON)return false;
#endif
 return true;
}
int main(void){
 if(setup())status=0x600d0000u+APP;
 else {DMACONbits.ON=0;SPI1CON1bits.ON=0;_TRISF3=1;status=0xdead0000u+APP;}
 for(;;)__asm__ volatile("pwrsav #1");
}
