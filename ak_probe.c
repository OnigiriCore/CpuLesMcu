/* dsPIC33AK512MPS512 only. Compile/link probe for separate bench fixtures.
 * Require reset-state ownership, no concurrent peripheral/DMA writers.
 * No stage enables a PWM, comparator, SPI or output driver. */
#ifndef HOST_FAKE
#include <xc.h>
#endif
#include <mcu_hal/gpio.h>
struct pin { volatile uint32_t *tris, *port, *analog; uint32_t bit; };
#include "ak_map.h"
#ifndef HOST_FAKE
_Static_assert(_DAC1DAT_DACDAT_POSITION == 16 && _PG1IOCON2_CLDAT_MASK == 0x30u &&
               _PG1IOCON2_FLT1DAT_MASK == 0xc0u && _PG1IOCON2_OVRDAT_MASK == 0x3000u &&
               _PG1IOCON2_OVRENH_MASK == 0x200000u && _PG1IOCON2_OVRENL_MASK == 0x100000u,
               "review host register model");
#endif

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t id, const mcu_hal_gpio_config_t *cfg)
{
    if (!cfg || id >= LANES) return MCU_HAL_EINVAL;
    if (cfg->direction != MCU_HAL_GPIO_INPUT || cfg->pull_up || cfg->analog ||
        cfg->drive != MCU_HAL_GPIO_PUSH_PULL || cfg->initial_level)
        return MCU_HAL_ENOTSUP;
    const struct pin *p = &lane[id];
    *p->tris |= p->bit;
    if (p->analog) *p->analog &= ~p->bit;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t id, bool level)
{
    (void)level;
    return id >= LANES ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t id, bool *level)
{
    if (!level || id >= LANES) return MCU_HAL_EINVAL;
    const struct pin *p = &lane[id];
    if (!(*p->tris & p->bit) || (p->analog && (*p->analog & p->bit)))
        return MCU_HAL_ESTATE;
    *level = (*p->port & p->bit) != 0;
    return MCU_HAL_OK;
}

/* Commissioning only. This is a sequential CPU scan, not the SPI datapath. */
mcu_hal_status_t scan_inputs(uint8_t *buf, unsigned count)
{
    const mcu_hal_gpio_config_t cfg = {MCU_HAL_GPIO_INPUT, MCU_HAL_GPIO_PUSH_PULL,
                                       false, false, false};
    if (!buf || count < (LANES+7)/8) return MCU_HAL_EINVAL;
    for (unsigned i=0; i<LANES; i++) {
        bool v;
        mcu_hal_status_t s = mcu_hal_gpio_configure(i, &cfg);
        if (s != MCU_HAL_OK) return s;
        s = mcu_hal_gpio_read(i, &v);
        if (s != MCU_HAL_OK) return s;
        if (!(i%8)) buf[i/8] = 0;
        if (v) buf[i/8] |= 1u << (i%8);
    }
    return MCU_HAL_OK;
}

/* PG1 fixture, separate from Pinzilla. Populate only the candidate CMP1
 * mask and low overrides. Board polarity, DAC mux, PCI acceptance,
 * termination and blanking still require device-specific validation. */
mcu_hal_status_t stage_limit(bool latched_fault, uint16_t dac_code)
{
    if (!dac_code || dac_code > 4095u) return MCU_HAL_ERANGE;
    if ((PG1CON & _PG1CON_ON_MASK) ||
        (PG1IOCON1 & (_PG1IOCON1_PENH_MASK | _PG1IOCON1_PENL_MASK)) ||
        (DAC1CON & (_DAC1CON_DACEN_MASK | _DAC1CON_DACOEN_MASK)))
        return MCU_HAL_EBUSY;
    PG1IOCON2 = (PG1IOCON2 & ~(_PG1IOCON2_CLDAT_MASK | _PG1IOCON2_FLT1DAT_MASK |
                               _PG1IOCON2_OVRDAT_MASK)) |
                _PG1IOCON2_OVRENH_MASK | _PG1IOCON2_OVRENL_MASK;
    DAC1DAT = (DAC1DAT & ~_DAC1DAT_DACDAT_MASK) |
              ((uint32_t)dac_code << _DAC1DAT_DACDAT_POSITION);
    PG1CLPCI2 = latched_fault ? 0 : 0x10000000u;
    PG1F1PCI2 = latched_fault ? 0x10000000u : 0;
    return MCU_HAL_OK;
}

#ifndef HOST_FAKE
/* Passive link target only. Keep staging routines for disassembly review. */
volatile uint32_t observations[4];
int main(void)
{
    observations[0] = PG1STAT;
    observations[1] = DAC1CMP;
    observations[2] = DMA0STAT;
    observations[3] = SPI1CON1;
    for (;;) { }
}
#endif
