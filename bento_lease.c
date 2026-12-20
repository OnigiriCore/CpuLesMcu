/* PIC18F56Q35. Eight copies of one active-high lease.
 * Keep RA0 low through initialization. No loads except logic probes. */
#include <xc.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE)
#error "Wrong bench"
#endif
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_1MHZ
#pragma config WDTE = OFF
#pragma config CPUHALT = OFF
#pragma config CLBSU = OFF

void main(void)
{
    TRISA=TRISF=0xff;
    ANSELA=ANSELF=0;
    LATA=LATF=0;
    CLCIN0PPS=0;
    T2INPPS=0;
    T2CON=0;
    T2HLT=4;            /* Free running, reset on rising edge, PSYNC=0 */
    T2CLKCON=4;         /* LFINTOSC, independent of FOSC */
    T2RST=0;
    T2PR=247;
    T2TMR=0;

    CLCSELECT=0;
    CLCnCON=0;
    CLCnSEL0=0; CLCnSEL1=20; CLCnSEL2=0; CLCnSEL3=0;
    CLCnGLS0=2; CLCnGLS1=0; CLCnGLS2=0; CLCnGLS3=0;
    CLCnPOL=6;          /* D=1, hold reset during initialization */
    CLCnCON=0x84;
    CLCnPOL=2;
    CLCnGLS2=8;         /* timeout pulse asynchronously clears Q */
    RA1PPS=1; RA2PPS=1; RA3PPS=1; RA4PPS=1;
    RF0PPS=1; RF1PPS=1; RF2PPS=1; RF3PPS=1;
    if (!(PORTA&1) && !(CLCDATA&1) && RA1PPS==1 && RA2PPS==1 &&
        RA3PPS==1 && RA4PPS==1 && RF0PPS==1 && RF1PPS==1 &&
        RF2PPS==1 && RF3PPS==1) {
        T2CON=0x80;
        TRISA=0xe1;
        TRISF=0xf0;
    }
    CPUDOZEbits.IDLEN=1;
    for (;;) { SLEEP(); NOP(); }
}
