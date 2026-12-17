/* Host register double. Constants model the AK header
 * used by the XC-DSC build. */
#include <assert.h>
#include <stdint.h>
#define HOST_FAKE
#define BANK(x) static volatile uint32_t TRIS##x, PORT##x
BANK(A); BANK(B); BANK(C); BANK(D); BANK(E); BANK(F); BANK(G); BANK(H);
static volatile uint32_t ANSELA, ANSELB, ANSELE;
static volatile uint32_t PG1CON, PG1IOCON1, PG1IOCON2, PG1CLPCI2, PG1F1PCI2, DAC1CON, DAC1DAT;
#define _PG1CON_ON_MASK 0x8000u
#define _PG1IOCON1_PENH_MASK 8u
#define _PG1IOCON1_PENL_MASK 4u
#define _DAC1CON_DACEN_MASK 0x8000u
#define _DAC1CON_DACOEN_MASK 0x100u
#define _PG1IOCON2_CLDAT_MASK 0x30u
#define _PG1IOCON2_FLT1DAT_MASK 0xc0u
#define _PG1IOCON2_OVRDAT_MASK 0x3000u
#define _PG1IOCON2_OVRENH_MASK 0x200000u
#define _PG1IOCON2_OVRENL_MASK 0x100000u
#define _DAC1DAT_DACDAT_POSITION 16u
#define _DAC1DAT_DACDAT_MASK 0xffff0000u
#include "ak_probe.c"

int main(void)
{
    uint8_t buf[(LANES+7)/8+1] = {0};
    buf[sizeof buf-1] = 0xfe;
    bool state;
    ANSELA=ANSELB=ANSELE=0xffff;
    assert(scan_inputs(buf, sizeof buf-2)==MCU_HAL_EINVAL && !TRISA);
    assert(mcu_hal_gpio_read(0,&state)==MCU_HAL_ESTATE);
    assert(mcu_hal_gpio_read(LANES,&state)==MCU_HAL_EINVAL);
    assert(mcu_hal_gpio_write(0,true)==MCU_HAL_ENOTSUP);
    mcu_hal_gpio_config_t out = {.direction=MCU_HAL_GPIO_OUTPUT};
    assert(mcu_hal_gpio_configure(0,&out)==MCU_HAL_ENOTSUP);
    for(unsigned i=0;i<LANES;i++) {
        *lane[i].port = lane[i].bit;
        assert(scan_inputs(buf,sizeof buf)==MCU_HAL_OK);
        for(unsigned j=0;j<sizeof buf-1;j++)
            assert(buf[j]==(j==i/8 ? 1u<<(i%8) : 0u));
        *lane[i].port = 0;
    }
    assert(buf[sizeof buf-1]==0xfe);
    assert(!(TRISB & 0x1a) && !(TRISC & 3) && !(TRISD & 14) && !(TRISF & 0x8f));
    assert((ANSELB & 0x1a)==0x1a);
    assert(stage_limit(false,0)==MCU_HAL_ERANGE);
    assert(stage_limit(true,4096)==MCU_HAL_ERANGE);
    PG1CON=0x8000;
    assert(stage_limit(false,1)==MCU_HAL_EBUSY);
    PG1CON=0; PG1IOCON1=4;
    assert(stage_limit(false,1)==MCU_HAL_EBUSY);
    PG1IOCON1=0; DAC1CON=0x100;
    assert(stage_limit(true,1)==MCU_HAL_EBUSY);
    assert(!(PG1IOCON2|PG1CLPCI2|PG1F1PCI2|DAC1DAT));
    DAC1CON=0; DAC1DAT=0x55aa; PG1IOCON2=0x31ff;
    assert(stage_limit(false,4095)==MCU_HAL_OK);
    assert(PG1IOCON2==0x30010f && DAC1DAT==0x0fff55aa);
    assert(!PG1F1PCI2 && PG1CLPCI2==0x10000000);
    assert(stage_limit(true,1)==MCU_HAL_OK);
    assert(!PG1CLPCI2 && PG1F1PCI2==0x10000000 && DAC1DAT==0x155aa);
    assert(!(PG1CON|PG1IOCON1|DAC1CON));
    return 0;
}
