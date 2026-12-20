/* Pinzilla duplex85. Isolated, dedicated logic fixture only. See DUPLEX.md.
 * RF7 must be pulled LOW. Every falling edge executes one register write!
 * Reset to resynchronize. No CPU validation or automatic timeout. */
#include <stdint.h>
#include <stdbool.h>
#ifndef PIN_MODEL
#include <xc.h>
#if !defined(__dsPIC33AK512MPS512__) || !defined(LOGIC_FIXTURE)
#error "Read DUPLEX.md and select the isolated dsPIC33AK512MPS512 fixture"
#endif
#pragma config JTAGEN = OFF
#pragma config WDTEN = SW
#endif

enum { FRAME=64, STEPS=24, SPAN=38, RX=39 };
static volatile struct {
    uint32_t word;
    /* TX reads [0..63], RX stores [39..102]. By TX slot 39 all 24
       staged writes are available to echo. Slot 63 primes the next tag. */
    uint32_t data[RX+FRAME];
    uint32_t target[STEPS], clear[STEPS], set[STEPS];
} buf __attribute__((aligned(4)));
volatile uint32_t lab_status;
struct bank { volatile uint32_t *port,*lat,*tris; uint32_t use; };
#define BANK(p,m) {&PORT##p,&LAT##p,&TRIS##p,m}
static const struct bank banks[8]={
    BANK(A,0xffff),BANK(B,0xffe5),BANK(C,0xfffc),BANK(D,0xfff1),
    BANK(E,0x07ff),BANK(F,0x0f60),BANK(G,0x03f7),BANK(H,0x0007)
};

/* All addresses and masks are local. Never copy wire data to DMA controls. */
static bool tables(void)
{
    for(unsigned i=0;i<8;i++) {
        const struct bank *b=&banks[i];
        uintptr_t base=(uintptr_t)&PORTA+20*i;
        if((uintptr_t)b->port!=base || (uintptr_t)b->lat!=base+4 ||
           (uintptr_t)b->tris!=base+8) return false;
        *b->tris=0xffff;
        *b->lat=0;
        for(unsigned j=i;j<STEPS;j+=8) {
            bool dir=j<8 || j>=16;
            buf.target[j]=(uintptr_t)(dir?b->tris:b->lat);
            buf.clear[j]=~b->use;
            /* Reserved pins remain inputs except SDO1. */
            buf.set[j]=dir ? (0xffffu & ~b->use & ~(i==5?8u:0u)) : 0u;
            buf.data[RX+j]=dir ? 0xffff : 0;
        }
    }
    buf.data[38]=0x454e4431u;

    return true;
}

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

static bool setup(void)
{
    if(DMACONbits.ON || SPI1CON1bits.ON || !tables()) return false;
    ANSELA=0; ANSELB&=~0xffe5u; ANSELE&=~3u; ANSELF&=~1u;
    if((PORTF&0x86)!=4) return false;
    RPCONbits.IOLOCK=0;
    _SDI1R=81; _SCK1R=82; _SS1R=83; _RP84R=_RPOUT_SDO1;
    _INT1R=88; _INT2R=88;
    RPCONbits.IOLOCK=1;
    if(_SDI1R!=81 || _SCK1R!=82 || _SS1R!=83 || _RP84R!=25 ||
       _INT1R!=88 || _INT2R!=88) return false;
    SPI1CON1=_SPI1CON1_SSEN_MASK|_SPI1CON1_CKE_MASK|_SPI1CON1_MODE32_MASK;
    SPI1IMSK=_SPI1IMSK_SPIRBFEN_MASK;
    _SPI1RXIE=0; _SPI1RXIF=0;
    _INT1IE=0; _INT2IE=0; _INT1EP=0; _INT2EP=1;
    _INT1IF=0; _INT2IF=0;
    DMACON=0; DMACONbits.ON=1;
    DMALOW=(uintptr_t)&buf; DMAHIGH=(uintptr_t)&buf+sizeof buf-1;
    /* One SPI RX completion drains BUF first, then stores and refills.
       DMA2 completion samples PORTA through TRISH for the NEXT frame. */
    CH(3,0x5b,&PORTA,buf.data,SPAN,1,1,3,0);
    CH(2,0x59,buf.data,&SPI1BUF,FRAME,1,0,1,1);
    CH(1,0x59,&buf.word,&buf.data[RX],FRAME,0,1,1,0);
    CH(0,6,&SPI1BUF,&buf.word,1,0,0,1,1);
#ifdef ENABLE_STEP
    /* Rising edge prepares an idle channel. Falling edge executes it.
       DADDR must stay live across wraps. Only SRC and CNT reload on 7. */
    CH(4,1,buf.target,&DMA7DST,STEPS,1,0,1,0);
    CH(5,1,buf.clear,&DMA7CLR,STEPS,1,0,1,0);
    CH(6,1,buf.set,&DMA7SET,STEPS,1,0,1,0);
    CH(7,2,&buf.data[RX],&buf.word,STEPS,1,0,1,0);
    DMA7CLR=0xffffffffu;
#endif
    if((PORTF&0x86)!=4 || !DMA0CHbits.CHEN || !DMA3CHbits.CHEN) return false;
    _TRISF3=0;
    SPI1CON1bits.ON=1;
    SPI1BUF=0x50494e31u;
    return SPI1CON1bits.ON;
}

int main(void)
{
    if(!setup()) {
        DMACONbits.ON=0; SPI1CON1bits.ON=0;
        for(unsigned i=0;i<8;i++) *banks[i].tris=0xffff;
        lab_status=0xe0850001u;
    } else {
#ifdef ENABLE_STEP
        lab_status=0x600d4055u;
#else
        lab_status=0x600d5055u;
#endif
    }
#ifdef BENTO_IDLE
    for(;;) __asm__ volatile("pwrsav #1");
#else
    for(;;) __asm__ volatile("nop");
#endif
}
