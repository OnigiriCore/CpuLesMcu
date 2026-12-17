/* Reset-state PIC16F13214 / PIC18F56Q35. Pull request and permit low,
 * fault high before reset. Hold until locked is high. Logic loads only. */
#include <stdint.h>
#ifndef HOST_TEST
#include <xc.h>
#ifndef LOGIC_FIXTURE
#error "Isolated logic bench only"
#endif
#pragma config FEXTOSC = OFF
#pragma config WDTE = OFF
#pragma config CPUHALT = OFF
#pragma config CLBSU = OFF
#if defined(_18F56Q35)
#pragma config RSTOSC = HFINTOSC_1MHZ
#define FEEDBACK 39
#elif defined(_16F13214)
#pragma config RSTOSC = HFINTOSC_1MHz
#define FEEDBACK 35
#else
#error "Unexpected target"
#endif
#endif

/* CLC1 exposes the inverted Q (locked). CLC2 requires !locked.
 * Each gate uses two bits per input, negative first, then positive. */
static const uint8_t cells[2][10]={
    /* SEL0..3     GLS0..3               POL   CON */
    {0,1,2,0,       2,0,0x24,0,          0x82,0x84},
    {0,1,2,FEEDBACK,2,8,0x10,0x40,       0,   0x82}
};

#ifndef HOST_TEST
void main(void)
{
    TRISA=0xff;
    LATA=0;
    ANSELA=0;
    CLCIN0PPS=0;
    CLCIN1PPS=1;
#if defined(_18F56Q35)
    TRISBbits.TRISB0=1;
    ANSELBbits.ANSELB0=0;
    CLCIN2PPS=8;
#else
    CLCIN2PPS=2;
#endif
    for (uint8_t n=0;n<2;++n) {
        CLCSELECT=n;
        CLCnCON=0;
        CLCnSEL0=cells[n][0]; CLCnSEL1=cells[n][1];
        CLCnSEL2=cells[n][2]; CLCnSEL3=cells[n][3];
        CLCnGLS0=cells[n][4]; CLCnGLS1=cells[n][5];
        CLCnGLS2=cells[n][6]; CLCnGLS3=cells[n][7];
        CLCnPOL=cells[n][8]; CLCnCON=cells[n][9];
    }
    RA4PPS=2;
    RA5PPS=1;
    if ((PORTA&3)==0 && RA4PPS==2 && RA5PPS==1 &&
        (CLCDATA&3)==1) TRISA=0xcf;
    for (;;) { SLEEP(); NOP(); }
}
#endif
