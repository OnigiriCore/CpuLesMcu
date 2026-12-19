/* PIC18F56Q35, isolated 48-pin fixture, no external driver or load.
 * One 16-byte image per CS. The DMA cursor resets by count, not by CS.
 * DS40002671B sections 7, 16, 21, 33 and 38. */
#include <xc.h>
#include <stdint.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE)
#error "Read Swiss.md before building for an isolated bench"
#endif
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config WDTE = OFF
#pragma config CPUHALT = OFF
#pragma config CLBSU = OFF

volatile uint8_t swiss_ready;
static volatile uint8_t frame[16];

/* Trigger, source and destination sizes, pointer control. Never set either
 * reload-stop bit. The smaller count is the number of bytes per request. */
#define ROUTE(ch,irq,src,dst,ss,ds,mode) do { \
    DMASELECT=(ch)-1; DMAnCON0=0; DMAnCON1=(mode); \
    DMAnSSA=(uintptr_t)(src); DMAnDSA=(uint16_t)(uintptr_t)(dst); \
    DMAnSSZ=(ss); DMAnDSZ=(ds); DMAnSIRQ=(irq); DMAnAIRQ=0; \
    if(DMAnSSA!=(uintptr_t)(src) || DMAnDSA!=(uintptr_t)(dst) || \
       DMAnSSZ!=(ss) || DMAnDSZ!=(ds) || DMAnSIRQ!=(irq) || DMAnCON1!=(mode)) return; \
} while(0)

static void setup(void)
{
    TRISA=TRISB=TRISC=TRISD=TRISF=0xff;
    ANSELA=ANSELB=ANSELC=ANSELF=0;
    LATC=LATD=0;
    uint16_t guard=65535;
    while(!VDDIO2STATbits.RDY) if(!--guard) return;
    if(!PORTAbits.RA5 || PORTBbits.RB1) return;
    SPI1SCKPPS=9; SPI1SDIPPS=10; SPI1SSPPS=5;
    /* Descending destination order makes P2 the first duty in each pair. */
    RF0PPS=0x0f; RF1PPS=0x0e; RB3PPS=0x11; RB4PPS=0x10;
    if(SPI1SCKPPS!=9 || SPI1SDIPPS!=10 || SPI1SSPPS!=5 ||
       RF0PPS!=0x0f || RF1PPS!=0x0e || RB3PPS!=0x11 || RB4PPS!=0x10) return;
    SPI1CON0=0; SPI1CON1=0x44; SPI1CON2=1; SPI1TWIDTH=0;
    PWM1CON=PWM2CON=0;
    PWM1CLK=PWM2CLK=2;        /* FOSC */
    PWM1S1CFG=PWM2S1CFG=0;   /* left aligned */
    PWM1CPRE=PWM2CPRE=0;
    PWM1PR=PWM2PR=0xffff;
    PWM1S1P1=PWM1S1P2=PWM2S1P1=PWM2S1P2=0;
    PWM1LDS=PWM2LDS=12;      /* DMA2 destination done requests both loads */
    PWM1CON=PWM2CON=0x80;

    /* SPI RX -> DMA1 -> DMA3 -> DMA4 -> DMA2 -> buffered PWM loads. */
    ROUTE(1,0x34,&SPI1RXB,frame,1,16,0x40);
    ROUTE(3,0x19,&frame[2],&PWM1S1P2H,4,4,0x82);
    ROUTE(4,0x21,&frame[6],&PWM2S1P2H,4,4,0x82);
    ROUTE(2,0x25,&frame[12],&LATC,2,2,0x42);
    DMA1PR=1; DMA3PR=2; DMA4PR=3; DMA2PR=4;
    PRLOCK=0x55; PRLOCK=0xaa; PRLOCKbits.PRLOCKED=1;
    if(!PRLOCKbits.PRLOCKED) return;
    for(uint8_t ch=4;ch;--ch){
        DMASELECT=ch-1;
        DMAnCON0=0xc0;
        if((DMAnCON0&0xc0)!=0xc0) return;
    }
    if(!PORTAbits.RA5 || PORTBbits.RB1 || !PWM1CONbits.EN || !PWM2CONbits.EN) return;
    SPI1CON0=0x80;
    if(!SPI1CON0bits.EN) return;
    TRISC=TRISD=0; TRISF=0xfc; TRISB=0xe7;
    swiss_ready=1;
}
void main(void)
{
    setup();
    CPUDOZEbits.IDLEN=1;
    for(;;) SLEEP();
}
