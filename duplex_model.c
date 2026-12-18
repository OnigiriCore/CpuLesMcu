/* Host register doubles for the actual firmware setup. No MCU timing model.
 * Built without PIE so every address in the 32-bit target table fits. */
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define PIN_MODEL
#define main firmware_main
static uint32_t gpio[40];
#define PORTA gpio[0]
#define LATA gpio[1]
#define TRISA gpio[2]
#define PORTB gpio[5]
#define LATB gpio[6]
#define TRISB gpio[7]
#define PORTC gpio[10]
#define LATC gpio[11]
#define TRISC gpio[12]
#define PORTD gpio[15]
#define LATD gpio[16]
#define TRISD gpio[17]
#define PORTE gpio[20]
#define LATE gpio[21]
#define TRISE gpio[22]
#define PORTF gpio[25]
#define LATF gpio[26]
#define TRISF gpio[27]
#define PORTG gpio[30]
#define LATG gpio[31]
#define TRISG gpio[32]
#define PORTH gpio[35]
#define LATH gpio[36]
#define TRISH gpio[37]
#define LAT_A(i) gpio[5*(i)+1]
#define DIR_A(i) gpio[5*(i)+2]
static unsigned _SPI1RXIE,_SPI1RXIF,_INT1IE,_INT2IE,_INT1EP,_INT2EP,_INT1IF,_INT2IF;
static unsigned ANSELA,ANSELB,ANSELE,ANSELF,_SDI1R,_SCK1R,_SS1R,_RP84R,_INT1R,_INT2R;
static unsigned SPI1CON1,SPI1IMSK,DMACON,_TRISF3;
static uint32_t SPI1BUF;
static uintptr_t DMALOW,DMAHIGH;
static struct { unsigned IOLOCK,ON; } RPCONbits,DMACONbits,SPI1CON1bits;
enum { _RPOUT_SDO1=25, _SPI1CON1_SSEN_MASK=128, _SPI1CON1_CKE_MASK=256,
       _SPI1CON1_MODE32_MASK=2048, _SPI1IMSK_SPIRBFEN_MASK=1 };
struct config { int SIZE,SAMODE,DAMODE,TRMODE,RELOADS,RELOADD,RELOADC,DONEEN,CHEN; };
#define MOCK(n) unsigned _DMA##n##IE,_DMA##n##IF,DMA##n##CH,DMA##n##SEL, \
    DMA##n##CNT,DMA##n##CLR,DMA##n##SET,DMA##n##INV; \
    static uint32_t DMA##n##SRC,DMA##n##DST; static struct config DMA##n##CHbits
MOCK(0); MOCK(1); MOCK(2); MOCK(3); MOCK(4); MOCK(5); MOCK(6); MOCK(7);
#include "duplex85.c"
#undef main
struct channel {
    struct config c;
    unsigned trigger,length,index;
    uint32_t src,*dst;
    uint32_t *clear,*set;
};
static struct channel ch[8];
#define INIT(n) ch[n]=(struct channel){DMA##n##CHbits,DMA##n##SEL,DMA##n##CNT,0, \
    DMA##n##SRC,&DMA##n##DST,&DMA##n##CLR,&DMA##n##SET}

void boot(void)
{
    memset(gpio,0,sizeof gpio);
    memset((void *)&buf,0,sizeof buf);
    DMACONbits.ON=SPI1CON1bits.ON=0;
    PORTF=4;
    assert((uintptr_t)gpio < UINT32_MAX && setup());
    assert(_INT1EP==0 && _INT2EP==1 && _INT1R==88 && _INT2R==88);
    DIR_A(5)&=~8u;
    INIT(0); INIT(1); INIT(2); INIT(3);
    INIT(4); INIT(5); INIT(6); INIT(7);
}

static void event(unsigned trigger)
{
    for(unsigned n=0;n<8;n++) {
        struct channel *d=&ch[n];
        if(!d->c.CHEN || d->trigger!=trigger) continue;
        assert(d->c.SIZE==2 && d->c.RELOADC && d->c.RELOADS);
        assert(d->c.TRMODE==1 || d->c.TRMODE==3);
        assert(n!=7 || !d->c.RELOADD);
        do {
            unsigned i=d->index;
            volatile uint32_t *src=(volatile uint32_t *)(uintptr_t)d->src;
            volatile uint32_t *dst=(volatile uint32_t *)(uintptr_t)*d->dst;
            assert(i<d->length);
            dst[i*d->c.DAMODE]=(src[i*d->c.SAMODE]&~*d->clear)|*d->set;
            d->index=(i+1)%d->length;
        } while(d->c.TRMODE==3 && d->index);
        if(!d->index && d->c.DONEEN) event(0x59+n);
    }
}
uint32_t exchange(uint32_t word)
{
    uint32_t result=SPI1BUF;
    SPI1BUF=word;
    event(6);
    return result;
}
void pulse(void) { event(1); event(2); }
void pads(unsigned i,uint32_t value) { gpio[i*5]=value; }
uint32_t reg(unsigned i) { assert(i<40); return gpio[i]; }

#include <stdio.h>
int main(void)
{
    uint32_t request[73], response[64+24*16];
    boot();
    while(fread(request,4,73,stdin)==73) {
        for(unsigned i=0;i<8;i++) pads(i,request[i]);
        for(unsigned i=0;i<64;i++) response[i]=exchange(request[8+i]);
        for(unsigned j=0;j<24;j++) {
            if(request[72]) pulse();
            for(unsigned i=0;i<8;i++) {
                response[64+j*16+i]=LAT_A(i);
                response[72+j*16+i]=DIR_A(i);
            }
        }
        assert(fwrite(response,4,448,stdout)==448);
    }
    return ferror(stdin) || ferror(stdout);
}
