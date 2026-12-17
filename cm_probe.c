/* PIC32CM1216MC00048 candidate. Supply clocks and reset peripherals first.
 * Describe an inactive configuration. Never enable CCL/AC or route output.
 * Verify event level behavior and RS input order before attempting an enable. */
#include <xc.h>
#include <mcu_hal/status.h>
#include "mc_board.h"

struct route {
    uint32_t channel[2], user[2], lut[2], comp;
    uint8_t scaler[2];
};

mcu_hal_status_t plan_thermal(struct route *p, unsigned low, unsigned high, bool set_even)
{
    if (!p || low >= high || high > 63) return MCU_HAL_EINVAL;
    p->scaler[0] = low;
    p->scaler[1] = high;
    p->comp = AC_COMPCTRL_MUXPOS_AIN0 | AC_COMPCTRL_MUXNEG_VSCALE |
              AC_COMPCTRL_SPEED_HIGH | AC_COMPCTRL_RUNSTDBY_Msk;
    p->channel[0] = EVSYS_CHANNEL_PATH_ASYNCHRONOUS | EVSYS_CHANNEL_EVGEN(EVENT_ID_GEN_AC_COMP_0);
    p->channel[1] = EVSYS_CHANNEL_PATH_ASYNCHRONOUS | EVSYS_CHANNEL_EVGEN(EVENT_ID_GEN_AC_COMP_1);
    for (unsigned i=0; i<2; ++i) {
        bool set = i==(set_even ? 0u : 1u);
        p->user[i] = EVSYS_USER_CHANNEL(set ? 1 : 2);
        /* Set below low (invert comparator), reset above high. */
        p->lut[i] = CCL_LUTCTRL_LUTEI_ENABLE | CCL_LUTCTRL_INSEL0_EVENT |
                    CCL_LUTCTRL_TRUTH(set ? 0x55u : 0xaau);
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t cm_stage(unsigned low, unsigned high, bool set_even)
{
    struct route p;
    if (plan_thermal(&p,low,high,set_even)!=MCU_HAL_OK) return MCU_HAL_EINVAL;
    if ((AC_REGS->AC_CTRLA & AC_CTRLA_ENABLE_Msk) || AC_REGS->AC_SYNCBUSY ||
        (CCL_REGS->CCL_CTRL & CCL_CTRL_ENABLE_Msk) ||
        EVSYS_REGS->EVSYS_CHANNEL[0] || EVSYS_REGS->EVSYS_CHANNEL[1] ||
        EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_CCL_LUTIN_0] ||
        EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_CCL_LUTIN_1]) return MCU_HAL_EBUSY;
    CCL_REGS->CCL_CTRL = CCL_CTRL_RUNSTDBY_Msk;
    CCL_REGS->CCL_SEQCTRL[0] = CCL_SEQCTRL_SEQSEL_RS;
    AC_REGS->AC_EVCTRL = AC_EVCTRL_COMPEO0_Msk | AC_EVCTRL_COMPEO1_Msk;
    for (unsigned i=0; i<2; ++i) {
        AC_REGS->AC_SCALER[i] = AC_SCALER_VALUE(p.scaler[i]);
        AC_REGS->AC_COMPCTRL[i] = p.comp;
        if (AC_REGS->AC_SYNCBUSY) return MCU_HAL_EBUSY; /* reset before retry */
        EVSYS_REGS->EVSYS_CHANNEL[i] = p.channel[i];
        EVSYS_REGS->EVSYS_USER[i ? EVENT_ID_USER_CCL_LUTIN_1 : EVENT_ID_USER_CCL_LUTIN_0] = p.user[i];
        CCL_REGS->CCL_LUTCTRL[i] = p.lut[i];
    }
    return MCU_HAL_OK;
}

volatile mcu_hal_status_t result;
int main(void)
{
    /* Retain the link probe without touching a live peripheral. */
    struct route preview;
    result = plan_thermal(&preview, 20, 24, true);
    for (;;) { }
}
