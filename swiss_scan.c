/* Firmware mode only. The linker supplies the bounds of the Q35 image.
 * See DS40002671B sections 7, 13 and 25. Called once after reset. */
#include <xc.h>
#include <stdint.h>
#if !defined(_18F56Q35) || !defined(LOGIC_FIXTURE) || !defined(SWISS_IMAGE)
#error "Expected PIC18F56Q35 with an external firmware-mode CLB image"
#endif
extern uint16_t start_clb_config, end_clb_config;
unsigned char swiss_clb_start(void)
{
    uintptr_t start=(uintptr_t)&start_clb_config;
    uintptr_t end=(uintptr_t)&end_clb_config;
    if(end<=start || end>0x10000ul || (start&1u) || end-start!=836u) return 0;
    CLBCON=0;
    CLBCLK=0x80;                 /* FOSC / 1 at 1 MHz, kept alive in Idle */
    SCANCON0=0;
    SCANPR=1;
    PRLOCK=0x55; PRLOCK=0xaa; PRLOCKbits.PRLOCKED=1;
    if(!PRLOCKbits.PRLOCKED || CLBCLK!=0x80) return 0;
    SCANLADR=start;
    SCANHADR=end-2;             /* inclusive last word */
    CRCCON0=0x90;
    CRCCON0bits.CRCGO=1;
    SCANCON0bits.SCANEN=1;
    SCANCON0bits.DPS=1;
    SCANCON0bits.SGO=1;
    uint16_t timeout=65535;
    while(SCANCON0bits.SGO) {
        if(!--timeout) { SCANCON0=0; CRCCON0=0; return 0; }
    }
    SCANCON0=0; CRCCON0=0;
    if(!CLBCONbits.LOAD) return 0;
    CLBCONbits.EN=1;
    return CLBCONbits.EN;
}
