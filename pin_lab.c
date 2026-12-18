/* dsPIC33AK512MPS512 bare package. No other writers to these ports.
 * RF0=MOSI RF1=SCK RF2=CSn RF3=MISO RF7=INHIBIT (raw build: COMMIT).
 * External isolated logic fixture only. Pull CS high, SCK low at reset. */
#include <stdbool.h>
#include <stdint.h>
#ifndef HOST_TEST
#include <xc.h>
#if !defined(__dsPIC33AK512MPS512__) || !defined(LOGIC_FIXTURE)
#error "Wrong bench"
#endif
#pragma config JTAGEN = OFF
#pragma config WDTEN = SW
#else
static uint32_t tris[8],port[8],lat[8];
#endif

struct bank { volatile uint32_t *dir,*in,*out; uint16_t mask; };
#ifdef HOST_TEST
#define BANK(p,n,m) {tris+n,port+n,lat+n,m}
#else
#define BANK(p,n,m) {&TRIS##p,&PORT##p,&LAT##p,m}
#endif
static const struct bank banks[]={
    BANK(A,0,0xffff), BANK(B,1,0xffe5), BANK(C,2,0xfffc), BANK(D,3,0xfff1),
    BANK(E,4,PIN_WIDTH==64?0xff:0x7ff),
#if PIN_WIDTH>64
    BANK(F,5,0xf60), BANK(G,6,PIN_WIDTH==80?0xf7:0x3f7),
#endif
#if PIN_WIDTH==85
    BANK(H,7,7),
#endif
};
enum { COUNT=sizeof banks/sizeof *banks, BITS=8+3*PIN_WIDTH };
volatile uint32_t lab_status;

static void release(void)
{
    for (unsigned i=0;i<COUNT;++i) *banks[i].dir |= banks[i].mask;
    for (unsigned i=0;i<COUNT;++i) *banks[i].out &= ~(uint32_t)banks[i].mask;
}

#ifndef RAW_DMA
_Static_assert(PIN_WIDTH==64 || PIN_WIDTH==80 || PIN_WIDTH==85,"unsupported width");
struct index { uint16_t bit; unsigned bank; };
static struct index map[PIN_WIDTH];
static uint16_t snapshot[COUNT],rx[3][COUNT];
static bool ready,active,last,tx,oe;
static unsigned count,command;
volatile uint32_t accepted,rejected;

static void setup(void)
{
    unsigned k=0;
    for(unsigned i=0;i<COUNT;i++)
        for(unsigned b=1;b<=0x8000u;b<<=1)
            if(banks[i].mask&b) map[k++]=(struct index){b,i};
}

static bool input_bit(unsigned k)
{
    if(k>=PIN_WIDTH) return false;
    struct index p=map[PIN_WIDTH-1-k];
    return (snapshot[p.bank]&p.bit)!=0;
}

static void commit(void)
{
    for(unsigned i=0;i<COUNT;i++) *banks[i].dir |= rx[0][i]&~rx[1][i];
    for(unsigned i=0;i<COUNT;i++) {
        volatile uint32_t *reg=banks[i].out;
        *reg=(*reg&~(uint32_t)rx[0][i])|(rx[0][i]&rx[2][i]);
    }
    for(unsigned i=0;i<COUNT;i++) *banks[i].dir &= ~(uint32_t)(rx[0][i]&rx[1][i]);
}

/* One RF sample. No interrupt or timebase. Host must stretch every phase. */
static void sample(unsigned rf)
{
    bool cs=(rf&4)!=0,clk=(rf&2)!=0;
    if(rf&128) {
        active=ready=oe=false;
        release();
    } else if(cs) {
        oe=false;
        if(active) {
            if(!clk && !last && command==0xa5 && count==BITS) {
                commit(); accepted++;
            } else rejected++;
        }
        active=false;
        ready=true;
    } else if(ready) {
        ready=false;
        if(!clk) {
            for(unsigned i=0;i<COUNT;i++) {
                snapshot[i]=*banks[i].in;
                rx[0][i]=rx[1][i]=rx[2][i]=0;
            }
            count=command=0;
            active=oe=true;
            tx=input_bit(0);
        }
    } else if(active && clk!=last) {
        if(!clk) tx=input_bit(count);
        else if(count<BITS) {
            if(count<8) command=command*2+(rf&1);
            else if(rf&1) {
                unsigned k=count-8;
                struct index p=map[PIN_WIDTH-1-k%PIN_WIDTH];
                rx[k/PIN_WIDTH][p.bank]|=p.bit;
            }
            count++;
        } else count=BITS+1;
    }
    last=clk;
}
#else
/* Separate fixed format: one raw 16-bit LAT word per port. No mask parser,
 * no MISO, no length check. Host raises RF7 only after draining last RX.
 * DMA0 receives, DMA1..7 fan out the commit event. Check repeat on bench. */
_Static_assert(PIN_WIDTH==64 || PIN_WIDTH==80 || PIN_WIDTH==82,"one DMA channel per port plus RX");
static volatile uint16_t words[COUNT] __attribute__((aligned(4)));
#define CHANNEL(n,trigger,src,dst,len,inc) do { \
    DMA##n##CH=0; DMA##n##SRC=(uintptr_t)(src); DMA##n##DST=(uintptr_t)(dst); \
    DMA##n##CNT=(len); DMA##n##SELbits.CHSEL=(trigger); \
    DMA##n##CHbits.SIZE=1; DMA##n##CHbits.DAMODE=(inc); \
    DMA##n##CHbits.TRMODE=1; DMA##n##CHbits.RELOADS=1; \
    DMA##n##CHbits.RELOADD=1; DMA##n##CHbits.RELOADC=1; \
    DMA##n##CHbits.CHEN=1; \
} while(0)
#ifdef STREAM
/* DS70005591D Table 13-2, repeated chaining. DMA errors can also signal
 * DMA0: use only a trusted continuous source and discard after any error. */
#define TRIGGER 0x59
#else
#define TRIGGER 1
#endif
#define COMMIT(n,p) CHANNEL(n,TRIGGER,&words[(n)-1],&LAT##p,1,0)
static bool start_dma(void)
{
    if ((PORTF&0x86u)!=4 || DMACONbits.ON || SPI1CON1bits.ON) return false;
    RPCONbits.IOLOCK=0;
    _SDI1R=81; _SCK1R=82; _SS1R=83; _INT1R=88;
    RPCONbits.IOLOCK=1;
    if (_SDI1R!=81 || _SCK1R!=82 || _SS1R!=83 || _INT1R!=88) return false;
    SPI1CON1=_SPI1CON1_SSEN_MASK|_SPI1CON1_CKE_MASK|_SPI1CON1_MODE16_MASK|
             _SPI1CON1_DISSDO_MASK;
    SPI1IMSK=_SPI1IMSK_SPIRBFEN_MASK;
    _SPI1RXIE=0; _INT1IE=0; _INT1EP=0; _INT1IF=0; _SPI1RXIF=0;
    DMACONbits.ON=1;
    DMALOW=(uintptr_t)words;
    DMAHIGH=(uintptr_t)words+sizeof words-1;
    CHANNEL(0,6,&SPI1BUF,words,COUNT,1);
#ifdef STREAM
    _DMA0IE=0; _DMA0IF=0;
    DMA0CHbits.CHEN=0;
    DMA0CHbits.DONEEN=1;
    DMA0CHbits.CHEN=1;
#endif
    COMMIT(1,A); COMMIT(2,B); COMMIT(3,C); COMMIT(4,D); COMMIT(5,E);
#if PIN_WIDTH>64
    COMMIT(6,F); COMMIT(7,G);
#endif
    SPI1CON1bits.ON=1;
    if (!SPI1CON1bits.ON || !DMA0CHbits.CHEN || (PORTF&0x86u)!=4) return false;
    for(unsigned i=0;i<COUNT;i++) *banks[i].dir &= ~(uint32_t)banks[i].mask;
    return true;
}
#endif

#ifndef HOST_TEST
int main(void)
{
    TRISF|=0x8fu;
    release();
    ANSELA=0; ANSELB&=~0xffe5u; ANSELE&=~3u; ANSELF&=~1u;
#ifdef RAW_DMA
#ifdef STREAM
    lab_status=start_dma()?0x600d3000u+PIN_WIDTH:0xe0000001u;
#else
    lab_status=start_dma()?0x600d1000u+PIN_WIDTH:0xe0000001u;
#endif
    for (;;) __asm__ volatile("nop");
#else
    setup();
    lab_status=0x600d2000u+PIN_WIDTH;
    for (;;) {
        unsigned rf=PORTF;
        if(rf&0x84) _TRISF3=1;
        sample(rf);
        if(oe) { _LATF3=tx; _TRISF3=0; }
    }
#endif
}
#endif
