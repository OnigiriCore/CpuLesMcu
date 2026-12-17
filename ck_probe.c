/* Separate dsPIC33CK256MP508 passive fixture. Requires exclusive ownership
 * after reset. Caller supplies the device-specific PCI selector.
 * Never transplant the AK bit mask into this five-bit field. */
#include <xc.h>
#include <mcu_hal/status.h>
#include "ck_board.h"

mcu_hal_status_t ck_stage(bool fault, uint16_t code, uint16_t selector)
{
    if (!selector || selector>31 || !code || code>4095) return MCU_HAL_ERANGE;
    if (PG1CONLbits.ON || PG1IOCONHbits.PENH || PG1IOCONHbits.PENL ||
        DAC1CONLbits.DACEN || DAC1CONLbits.DACOEN) return MCU_HAL_EBUSY;
    PG1IOCONLbits.OVRDAT = 0;
    PG1IOCONLbits.OVRENH = 1;
    PG1IOCONLbits.OVRENL = 1;
    PG1IOCONLbits.CLDAT = 0;
    PG1IOCONLbits.FLTDAT = 0;
    DAC1DATHbits.DACDAT = code;
    PG1CLPCIL = PG1CLPCIH = 0;
    PG1FPCIL = PG1FPCIH = 0;
    if (fault) {
        PG1FPCILbits.PSS = selector;
        PG1FPCIHbits.ACP = 3;
        PG1FPCILbits.TERM = 0;  /* software clear only */
    } else {
        PG1CLPCILbits.PSS = selector;
        PG1CLPCIHbits.ACP = 3;
        PG1CLPCILbits.TERM = 1; /* release after source falls, sync at EOC */
    }
    return MCU_HAL_OK;
}

volatile uint16_t ck_status;
int main(void)
{
    ck_status = PG1STAT;
    for (;;) { }
}
