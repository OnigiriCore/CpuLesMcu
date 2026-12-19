/* PPS and Idle. Define SWISS_IMAGE only with swiss_scan.c and the
 * corresponding firmware-mode bitstream. Standalone builds remain passive. */
#include <xc.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE)
#error "Wrong fixture"
#endif
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_1MHZ
#pragma config WDTE = OFF
#pragma config CPUHALT = OFF
#pragma config CLBSU = OFF
#ifdef SWISS_IMAGE
extern unsigned char swiss_clb_start(void);
#else
static unsigned char swiss_clb_start(void) { return 0; }
#endif
volatile unsigned char swiss_ready;
void main(void)
{
    TRISA=TRISC=TRISF=0xff;
    ANSELA=ANSELC=ANSELF=0;
    unsigned int guard=65535;
    while(!VDDIO2STATbits.RDY) if(!--guard) goto park;
    CLBIN0PPS=0; CLBIN1PPS=1; CLBIN2PPS=2;
    RF0PPS=0x2e; RF1PPS=0x2f; RF2PPS=0x30; RF3PPS=0x31;
    RF4PPS=0x32; RF5PPS=0x33; RF6PPS=0x34; RF7PPS=0x35;
#ifdef SWISS_WIDE
    RC0PPS=0x36; RC1PPS=0x37; RC2PPS=0x38;
    if(RC0PPS!=0x36 || RC1PPS!=0x37 || RC2PPS!=0x38) goto park;
#endif
    if(CLBIN0PPS!=0 || CLBIN1PPS!=1 || CLBIN2PPS!=2 ||
       RF0PPS!=0x2e || RF1PPS!=0x2f || RF2PPS!=0x30 || RF3PPS!=0x31 ||
       RF4PPS!=0x32 || RF5PPS!=0x33 || RF6PPS!=0x34 || RF7PPS!=0x35 ||
       (PORTA&3)!=1 || !swiss_clb_start() || !CLBCONbits.EN ||
       (PORTA&3)!=1) goto park;
    TRISF=0;
#ifdef SWISS_WIDE
    TRISC=0xf8;
#endif
    swiss_ready=1;
park:
    CPUDOZEbits.IDLEN=1;
    for(;;) SLEEP();
}
