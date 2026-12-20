/* Swiss single-purpose PIC18F56Q35 fixtures. Reset only, logic probes only.
 * DS40002671B sections 16, 21, 38, 43. RB6/7 reserved for ICSP. */
#include <xc.h>
#include <stdint.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE) || (defined(SCAN28)==defined(WAVE37))
#error "Select one isolated Q35 bench"
#endif
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config WDTE = OFF
#pragma config CPUHALT = OFF
#pragma config CLBSU = OFF
volatile uint8_t ready;
#define ROUTE(ch,irq,src,dst,ss,ds,mode) do { \
    DMASELECT=(ch)-1; DMAnCON0=0; DMAnCON1=(mode); \
    DMAnSSA=(uintptr_t)(src); DMAnDSA=(uint16_t)(uintptr_t)(dst); \
    DMAnSSZ=(ss); DMAnDSZ=(ds); DMAnSIRQ=(irq); DMAnAIRQ=0; \
    if(DMAnSSA!=(uintptr_t)(src) || DMAnDSA!=(uintptr_t)(dst) || \
       DMAnSSZ!=(ss) || DMAnDSZ!=(ds) || DMAnSIRQ!=(irq) || DMAnCON1!=(mode)) return; \
} while(0)

#ifdef SCAN28
/* Start on ANA0. ADC completion queues high then low and advances MUX. */
#ifdef SCAN_RAIL
static volatile uint8_t next[29]={1,2,3,4,5,6,7,8,9,10,11,12,13,16,17,18,
                                 32,33,34,40,41,42,43,44,45,46,47,57,0};
#else
static volatile uint8_t next[28]={1,2,3,4,5,6,7,8,9,10,11,12,13,16,17,18,
                                 32,33,34,40,41,42,43,44,45,46,47,0};
#endif
#else
/* Six consecutive LAT addresses per tick. Transfer writes never alter TRIS. */
#ifndef SWISS_SHIFT
#define SWISS_SHIFT 0
#endif
#if SWISS_SHIFT < 0 || SWISS_SHIFT > 7
#error "Timer2 prescaler out of range"
#endif
#ifdef TRIM37
#include "trim.h"
#if SWISS_SHIFT != 0 || TRIM_ROWS < 256 || TRIM_ROWS > 320 || TRIM_TICKS < 196 || TRIM_TICKS > 256
#error "Invalid calibrated profile"
#endif
#define BYTES (6 * TRIM_ROWS)
#else
#define TRIM_TICKS 250
#define BYTES (1536 >> SWISS_SHIFT)
#endif
#define SWISS_START (0x80 | (SWISS_SHIFT << 4))
static volatile uint8_t play[BYTES];
#ifdef LIVE
static volatile uint8_t staging[BYTES];
#else
static volatile uint8_t run=SWISS_START;
#endif
#endif
static void setup(void){
    TRISA=TRISB=TRISC=TRISD=TRISE=TRISF=0xff;
    ANSELA=ANSELB=ANSELC=ANSELE=ANSELF=0;
    LATA=LATB=LATC=LATD=LATE=LATF=0;
    uint16_t guard=65535;
    while(!VDDIO2STATbits.RDY) if(!--guard) return;
    if(!PORTDbits.RD5 || PORTCbits.RC3) return;
    SPI1SCKPPS=19; SPI1SSPPS=29;
    if(SPI1SCKPPS!=19 || SPI1SSPPS!=29) return;
    SPI1CON0=0; SPI1CON1=0x44; SPI1TWIDTH=0;
#ifdef SCAN28
    SPI1CON2=2; RC4PPS=0x1b; ADACTPPS=29;
    if(RC4PPS!=0x1b || ADACTPPS!=29) return;
    ANSELA=ANSELF=0xff; ANSELB=0x3f; ANSELC=7; ANSELE=7;
    ADCON0=0; ADREF=0; ADPCH=0; ADACQ=32;
    ADCON0bits.FM=1; ADCON0bits.CS=1;
    ADACT=1;
    ROUTE(1,0x0a,&ADRESH,&SPI1TXB,2,2,0x04);
    ROUTE(2,0x19,next,&ADPCH,sizeof next,1,0x02);
#else
    SPI1CON2=1; SPI1SDIPPS=20;
    if(SPI1SDIPPS!=20) return;
    T2CON=0; T2HLT=0; T2CLKCON=1; T2PR=TRIM_TICKS-1; T2TMR=0;
    ROUTE(1,0x3e,play,&LATA,BYTES,6,0x42);
#ifdef LIVE
    ROUTE(2,0x34,&SPI1RXB,staging,1,BYTES,0x40);
    ROUTE(3,0x1d,staging,play,BYTES,BYTES,0x42);
#else
    /* Destination stop disarms further RX until reset. */
    ROUTE(2,0x34,&SPI1RXB,play,1,BYTES,0x60);
    ROUTE(3,0x1d,&run,&T2CON,1,1,0);
#endif
#endif
    DMA1PR=1; DMA2PR=2; DMA3PR=3;
    PRLOCK=0x55; PRLOCK=0xaa; PRLOCKbits.PRLOCKED=1;
    if(!PRLOCKbits.PRLOCKED) return;
#ifdef SCAN28
    uint8_t n=2;
#else
    uint8_t n=3;
#endif
    while(n){
        DMASELECT=--n; DMAnCON0=0xc0;
        if((DMAnCON0&0xc0)!=0xc0) return;
    }
    if(!PORTDbits.RD5 || PORTCbits.RC3) return;
#ifdef SCAN_RAIL
    /* Reset-only fixture. Never infer a valid rail from a stale event alone. */
    if(VDDIO2CONbits.nIOMON || !PIR11bits.VDDIO2PORFIF || !VDDIO2STATbits.RDY) return;
#endif
    SPI1CON0=0x80;
    if(!SPI1CON0bits.EN) return;
#ifdef SCAN28
    SPI1TXB=0xff; SPI1TXB=0xff;
    ADCON0bits.ON=1;
#else
    TRISA=TRISF=0; TRISB=0xc0; TRISC=0x18; TRISD=0x20; TRISE=0xf8;
#ifdef LIVE
    T2CON=SWISS_START;
#endif
#endif
    ready=1;
}
void main(void){
    setup();
    CPUDOZEbits.IDLEN=1;
    for(;;) SLEEP();
}
