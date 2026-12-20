#include <xc.h>
#include <stdint.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE) || (defined(SPLIT)+defined(TO_HOST)+defined(FROM_HOST)+defined(BURST)+defined(FAST_IN)+defined(FAST_OUT)+defined(MV_IN)+defined(FAN28)+defined(FAN30)!=1)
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
/* All images start from reset with probes only. VDDIO2 is the host side. */
#ifdef BURST
static volatile uint8_t ring[64*29*2];
static volatile uint8_t next_channel[29]={1,2,3,4,5,6,7,8,9,10,11,12,13,
    16,17,18,32,33,34,40,41,42,43,44,45,46,47,57,0};
static volatile uint8_t complete=1;
#endif
#define SET(reg,val) do { reg=(val); if(reg!=(val)) return; } while(0)
#define CELL(k,input) do { \
    SET(CLCSELECT,k); CLCnCON=0; SET(CLCnSEL0,input); \
    SET(CLCnGLS0,2); SET(CLCnGLS1,2); SET(CLCnGLS2,0); SET(CLCnGLS3,0); \
    SET(CLCnPOL,0); CLCnCON=0x80; if((CLCnCON&0x87)!=0x80)return; \
} while(0)
#if defined(FAST_IN) || defined(FAST_OUT)
#ifndef SWISS_IMAGE
#error "Requires the matching EightPaths export"
#endif
extern unsigned char swiss_clb_start(void);
#endif
static void setup(void){
    TRISA=TRISB=TRISC=TRISD=TRISE=TRISF=0xff;
    ANSELA=ANSELB=ANSELC=ANSELE=ANSELF=0;
    LATA=LATB=LATC=LATD=LATE=LATF=0;
    uint16_t guard=65535;
    while(!VDDIO2STATbits.RDY) if(!--guard)return;
    if(VDDIO2CONbits.nIOMON)return;
#ifdef SPLIT
    /* RC3..6 are dedicated inputs of RW3..6. No shift clock. */
    SET(PORTWCON,0); SET(PORTWDF,0);
    SET(PORTWIN3,2); SET(PORTWIN4,2); SET(PORTWIN5,2); SET(PORTWIN6,2);
    SET(RA4PPS,0x29); SET(RB0PPS,0x2a); SET(RA5PPS,0x2b); SET(RB1PPS,0x2c);
    SET(CLCIN2PPS,24); SET(CLCIN3PPS,25); SET(CLCIN6PPS,26); SET(CLCIN7PPS,27);
    SET(CLCIN0PPS,0); SET(CLCIN1PPS,1); SET(CLCIN4PPS,2); SET(CLCIN5PPS,3);
    CELL(0,2); CELL(1,3); CELL(4,6); CELL(5,7);
    CELL(2,0); CELL(3,1); CELL(6,4); CELL(7,5);
    SET(RF0PPS,1); SET(RF1PPS,2); SET(RF2PPS,5); SET(RF3PPS,6);
    SET(RD4PPS,3); SET(RD5PPS,4); SET(RD6PPS,7); SET(RD7PPS,8);
    if(!VDDIO2STATbits.RDY)return;
    TRISA=0xcf; TRISB=0xfc; TRISF=0xf0; TRISD=0x0f;
#elif defined(FAST_IN) || defined(FAST_OUT)
#ifdef FAST_IN
    SET(CLBIN0PPS,24); SET(RF0PPS,46);
    SET(CLBIN1PPS,25); SET(RF1PPS,47);
    SET(CLBIN2PPS,26); SET(RF2PPS,48);
    SET(CLBIN3PPS,27); SET(RF3PPS,49);
    SET(CLBIN4PPS,28); SET(RF4PPS,50);
    SET(CLBIN5PPS,29); SET(RF5PPS,51);
    SET(CLBIN6PPS,30); SET(RF6PPS,52);
    SET(CLBIN7PPS,31); SET(RF7PPS,53);
    SET(PORTWCON,0); SET(PORTWDF,0);
    SET(PORTWIN3,2); SET(PORTWIN4,2); SET(PORTWIN5,2); SET(PORTWIN6,2);
    SET(RA4PPS,0x29); SET(RB0PPS,0x2a); SET(RA5PPS,0x2b); SET(RB1PPS,0x2c);
#else
    SET(CLBIN0PPS,0); SET(RD0PPS,46);
    SET(CLBIN1PPS,1); SET(RD1PPS,47);
    SET(CLBIN2PPS,2); SET(RD2PPS,48);
    SET(CLBIN3PPS,3); SET(RD3PPS,49);
    SET(CLBIN4PPS,4); SET(RC3PPS,50);
    SET(CLBIN5PPS,5); SET(RC4PPS,51);
    SET(CLBIN6PPS,6); SET(RC5PPS,52);
    SET(CLBIN7PPS,7); SET(RC6PPS,53);
    SET(CLCIN2PPS,8); CELL(2,2); SET(RD4PPS,3);
    SET(CLCIN3PPS,9); CELL(3,3); SET(RD5PPS,4);
    SET(CLCIN6PPS,10); CELL(6,6); SET(RD6PPS,7);
    SET(CLCIN7PPS,11); CELL(7,7); SET(RD7PPS,8);
#endif
    if(!swiss_clb_start() || !VDDIO2STATbits.RDY)return;
#ifdef FAST_IN
    TRISF=0; TRISA=0xcf; TRISB=0xfc;
#else
    TRISD=0; TRISC=0x87;
#endif
#else
#ifdef BURST
    if(!PIR11bits.VDDIO2PORFIF || (PORTD&0x70)!=0x20 || PORTCbits.RC3)return;
    SET(ADACTPPS,28); SET(INT1PPS,30); INTCON0bits.INT1EDG=1;
    SET(SPI1SCKPPS,19); SET(SPI1SSPPS,29); SET(RC4PPS,0x1b);
    SPI1CON0=0; SPI1CON1=0x44; SPI1CON2=2; SPI1TWIDTH=0;
    ANSELA=ANSELF=0xff; ANSELB=0x3f; ANSELC=7; ANSELE=7;
    ADCON0=0; ADREF=0; ADPCH=0; ADACQ=32;
    ADCON0bits.FM=1; ADCON0bits.CS=1; ADACT=1;
    /* ADC complete -> high,low to RAM. Source reload advances ADC mux.
       Destination reload freezes the record and signals RD0. */
    ROUTE(1,0x0a,&ADRESH,ring,2,sizeof ring,0x64);
    ROUTE(2,0x18,next_channel,&ADPCH,29,1,0x02);
    ROUTE(3,0x19,&complete,&LATD,1,1,0x20);
    ROUTE(4,0x50,ring,&SPI1TXB,sizeof ring,2,0x03);
    DMA4PR=4;
    uint8_t n=4;
#else
    T2CON=0; T2HLT=0; T2CLKCON=1; T2PR=159; T2TMR=0;
#if defined(MV_IN) || defined(FAN28) || defined(FAN30)
#ifdef MV_IN
#if MV_IN < 1 || MV_IN > 11
#error "Use TO_HOST for 0 or FROM_HOST for 12"
#endif
#define LO (((1u << MV_IN)-1u) & 255u)
#define HI ((((1u << MV_IN)-1u)>>8)<<3)
    ROUTE(1,0x3e,&PORTD,&LATF,1,1,0);
    ROUTE(2,0x19,&PORTC,&LATA,1,1,0);
    ROUTE(3,0x1d,&PORTF,&LATD,1,1,0);
    ROUTE(4,0x21,&PORTA,&LATC,1,1,0);
#else
    SET(PORTWCON,0); SET(PORTWDF,0);
    SET(PORTWIN3,2); SET(PORTWIN4,2); SET(PORTWIN5,2); SET(PORTWIN6,2);
    SET(RA4PPS,0x29); SET(RB0PPS,0x2a); SET(RA5PPS,0x2b); SET(RB1PPS,0x2c);
    SET(CLCIN2PPS,24); SET(CLCIN3PPS,25); SET(CLCIN6PPS,26); SET(CLCIN7PPS,27);
    CELL(2,2); CELL(3,3); CELL(6,6); CELL(7,7);
    SET(RB2PPS,3); SET(RB3PPS,4); SET(RB4PPS,7); SET(RB5PPS,8);
#ifdef FAN30
    SET(RB6PPS,3); SET(RB7PPS,4);
#endif
    ROUTE(1,0x3e,&PORTD,&LATF,1,1,0);
    ROUTE(2,0x19,&PORTD,&LATA,1,1,0);
    ROUTE(3,0x1d,&PORTD,&LATC,1,1,0);
    ROUTE(4,0x21,&PORTD,&LATE,1,1,0);
#endif
    DMA4PR=4;
    uint8_t n=4;
#else
#ifdef TO_HOST
    ROUTE(1,0x3e,&PORTF,&LATD,1,1,0);
    ROUTE(2,0x19,&PORTA,&LATC,1,1,0);
#else
    ROUTE(1,0x3e,&PORTD,&LATF,1,1,0);
    ROUTE(2,0x19,&PORTC,&LATA,1,1,0);
#endif
    uint8_t n=2;
#endif
#endif
    DMA1PR=1; DMA2PR=2; DMA3PR=3;
    PRLOCK=0x55; PRLOCK=0xaa; PRLOCKbits.PRLOCKED=1;
    if(!PRLOCKbits.PRLOCKED)return;
    while(n){
        DMASELECT=--n; DMAnCON0=0xc0;
        if((DMAnCON0&0xc0)!=0xc0)return;
    }
    if(!VDDIO2STATbits.RDY)return;
#ifdef BURST
    if((PORTD&0x70)!=0x20 || PORTCbits.RC3)return;
    SPI1CON0=0x80;
    if(!SPI1CON0bits.EN)return;
    TRISD=0xfe; ADCON0bits.ON=1;
#else
#if defined(MV_IN)
    TRISD=(uint8_t)LO; TRISF=(uint8_t)~LO;
    TRISC=(uint8_t)(0x87u|HI); TRISA=(uint8_t)~HI;
#elif defined(FAN30)
    TRISF=0; TRISA=0; TRISB=0; TRISC=0xf8; TRISE=0xf8;
#elif defined(FAN28)
    TRISF=0; TRISA=0; TRISB=0xc0; TRISC=0xf8; TRISE=0xf8;
#elif defined(TO_HOST)
    TRISD=0; TRISC=0x87;
#else
    TRISF=0; TRISA=0x87;
#endif
    T2CON=0x80;
#endif
#endif
    ready=1;
}
void main(void){
    setup();
    CPUDOZEbits.IDLEN=1;
    for(;;) SLEEP();
}
