/* PIC32CM1216MC00048, bare MCU, logic-level fixtures only.
 * Build exactly one route per image. Start from device reset, GCLK0.
 * No power-stage wiring. This is a lab candidate, not a protection device. */
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "pio/pic32cm1216mc00048.h"
#include "mc_board.h"
#ifndef LOGIC_FIXTURE
#error "Isolated logic bench only"
#endif
static bool dma_owned;

enum { THERMAL=3, CAPTURE=5, RECORDER=6, LEASE=7, WAVE=8, DIVIDER=9 };
_Static_assert(APP==3 || (APP>=5 && APP<=9), "invalid CM fixture");
volatile uint32_t lab_status;
#define WAIT(condition) do { unsigned guard=100000u; while (!(condition)) { \
    if (!--guard) { lab_status=0xe0000000u | __LINE__; return false; } } } while (0)
#define CHECK(action) do { if (!(action)) return false; } while (0)

static void mux(unsigned p, unsigned fn, bool input)
{
    port_group_registers_t *a=&PORT_REGS->GROUP[0];
    unsigned shift=4*(p&1);
    a->PORT_DIRCLR=1u<<p;
    a->PORT_PMUX[p/2]=(a->PORT_PMUX[p/2]&~(15u<<shift)) | (fn<<shift);
    a->PORT_PINCFG[p]=PORT_PINCFG_PMUXEN_Msk | (input?PORT_PINCFG_INEN_Msk:0);
}

static bool clock_on(unsigned id)
{
    GCLK_REGS->GCLK_PCHCTRL[id]=GCLK_PCHCTRL_GEN_GCLK0|GCLK_PCHCTRL_CHEN_Msk;
    WAIT(GCLK_REGS->GCLK_PCHCTRL[id]&GCLK_PCHCTRL_CHEN_Msk);
    return true;
}

static void route(unsigned ch, unsigned source, unsigned user)
{
    EVSYS_REGS->EVSYS_CHANNEL[ch]=EVSYS_CHANNEL_PATH_ASYNCHRONOUS |
                                   EVSYS_CHANNEL_EVGEN(source);
    EVSYS_REGS->EVSYS_USER[user]=EVSYS_USER_CHANNEL(ch+1);
}

/* DS60001638D section 35.6.2.7: even sets, odd resets. Expose Q last. */
static bool latch(bool thermal)
{
    CHECK(clock_on(CCL_GCLK_ID));
    CCL_REGS->CCL_SEQCTRL[0]=CCL_SEQCTRL_SEQSEL_RS;
    uint32_t in=thermal ? CCL_LUTCTRL_INSEL0_AC :
        CCL_LUTCTRL_INSEL0_EVENT|CCL_LUTCTRL_LUTEI_ENABLE;
    CCL_REGS->CCL_LUTCTRL[1]=in|CCL_LUTCTRL_TRUTH(0xaa)|CCL_LUTCTRL_ENABLE_Msk;
    CCL_REGS->CCL_LUTCTRL[0]=in|CCL_LUTCTRL_TRUTH(thermal?0x55:0xaa)|CCL_LUTCTRL_ENABLE_Msk;
    CCL_REGS->CCL_CTRL=CCL_CTRL_ENABLE_Msk;
    mux(7,MUX_PA07I_CCL_OUT0,false);
    return true;
}

static bool thermostat(void)
{
    CHECK(clock_on(AC_GCLK_ID));
    mux(4,MUX_PA04B_AC_AIN0,false);
    for (unsigned i=0;i<2;i++) {
        AC_REGS->AC_SCALER[i]=AC_SCALER_VALUE(i?24:20);
        AC_REGS->AC_COMPCTRL[i]=AC_COMPCTRL_MUXPOS_AIN0 |
            AC_COMPCTRL_MUXNEG_VSCALE|AC_COMPCTRL_SPEED_HIGH|AC_COMPCTRL_ENABLE_Msk;
        WAIT(!AC_REGS->AC_SYNCBUSY);
    }
    AC_REGS->AC_CTRLA=AC_CTRLA_ENABLE_Msk;
    WAIT(!AC_REGS->AC_SYNCBUSY);
    WAIT((AC_REGS->AC_STATUSB&AC_STATUSB_READY_Msk)==AC_STATUSB_READY_Msk);
    return latch(true);
}

typedef struct {
    uint16_t ctrl, count;
    uint32_t src, dst, next;
} desc;
_Static_assert(sizeof(desc)==16, "DMAC stride");
static desc base[12] __attribute__((aligned(16)));
volatile desc writeback[12] __attribute__((aligned(16)));
static desc second __attribute__((aligned(16)));
volatile uint16_t ring[16], capture[4][2];
static uint8_t stop_cmd=TC_CTRLBSET_CMD_STOP;
static uint16_t pattern[16]={64,128,192,256,320,384,448,512,960,832,704,576,448,320,192,64};

static void transfer(desc *d, unsigned ctrl, unsigned n, const volatile void *src,
                     volatile void *dst, desc *next)
{
    *d=(desc){ctrl|DMAC_BTCTRL_VALID_Msk,n,(uintptr_t)src,(uintptr_t)dst,(uintptr_t)next};
}

static void channel(unsigned ch, unsigned src, bool block)
{
    /* Use instance IDs from the exact device. Generic component enums differ. */
    DMAC_REGS->DMAC_CHID=ch;
    DMAC_REGS->DMAC_CHCTRLB=DMAC_CHCTRLB_TRIGSRC(src) |
        (block?DMAC_CHCTRLB_TRIGACT_BLOCK:DMAC_CHCTRLB_TRIGACT_BEAT);
    __DMB();
    DMAC_REGS->DMAC_CHCTRLA=DMAC_CHCTRLA_ENABLE_Msk;
}

static tc_count16_registers_t *const timers[]={
    &TC0_REGS->COUNT16,&TC1_REGS->COUNT16,&TC2_REGS->COUNT16,&TC3_REGS->COUNT16};
static bool timer(unsigned i, unsigned ctrl, unsigned ev, unsigned period, bool stopped)
{
    tc_count16_registers_t *t=timers[i];
    t->TC_CTRLA=ctrl;
    t->TC_EVCTRL=ev;
    if (!(ctrl&TC_CTRLA_CAPTEN0_Msk)) {
        t->TC_WAVE=TC_WAVE_WAVEGEN_MFRQ;
        t->TC_CC[0]=period-1;
        WAIT(!t->TC_SYNCBUSY);
    }
    t->TC_CTRLA=ctrl|TC_CTRLA_ENABLE_Msk;
    WAIT(!t->TC_SYNCBUSY);
    if (stopped) {
        t->TC_CTRLBSET=TC_CTRLBSET_CMD_STOP;
        WAIT(!t->TC_SYNCBUSY);
        WAIT(t->TC_STATUS&TC_STATUS_STOP_Msk);
        t->TC_COUNT=0;
        WAIT(!t->TC_SYNCBUSY);
        t->TC_INTFLAG=TC_INTFLAG_MC0_Msk;
    }
    return true;
}

static bool recorder(void)
{
    CHECK(clock_on(ADC0_GCLK_ID));
    mux(2,MUX_PA02B_ADC0_AIN0,false);
    adc_registers_t *a=ADC0_REGS;
    uint32_t cal=OTP5_FUSES_REGS->FUSES_OTP5_WORD_0;
    a->ADC_CALIB=ADC_CALIB_BIASCOMP(cal>>3)|ADC_CALIB_BIASREFBUF(cal);
    a->ADC_CTRLB=ADC_CTRLB_PRESCALER_DIV32;
    a->ADC_REFCTRL=ADC_REFCTRL_REFSEL_INTVCC2;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_INPUTCTRL=ADC_INPUTCTRL_MUXPOS_AIN0|ADC_INPUTCTRL_MUXNEG_GND;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_SAMPCTRL=7;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_WINLT=2047;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_CTRLC=ADC_CTRLC_RESSEL_12BIT|ADC_CTRLC_WINMODE_MODE1;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_EVCTRL=ADC_EVCTRL_STARTEI_Msk|ADC_EVCTRL_WINMONEO_Msk;
    a->ADC_CTRLA=ADC_CTRLA_ENABLE_Msk;
    WAIT(!a->ADC_SYNCBUSY);
    /* A single count interval after the first window event. Start events
       while already counting must not restart the delay. */
    CHECK(timer(1,0,TC_EVCTRL_TCEI_Msk|TC_EVCTRL_EVACT_START,18432,true));
    transfer(base,DMAC_BTCTRL_BEATSIZE_HWORD|DMAC_BTCTRL_DSTINC_Msk,16,
             &a->ADC_RESULT,ring+16,base);
    transfer(base+1,DMAC_BTCTRL_BEATSIZE_BYTE,1,&stop_cmd,&timers[0]->TC_CTRLBSET,NULL);
    channel(0,ADC0_DMAC_ID_RESRDY,false);
    channel(1,TC1_DMAC_ID_MC0,false);
    route(0,EVENT_ID_GEN_TC0_MC_0,EVENT_ID_USER_ADC0_START);
    route(1,EVENT_ID_GEN_ADC0_WINMON,EVENT_ID_USER_TC1_EVU);
    return timer(0,0,TC_EVCTRL_MCEO0_Msk,4096,false);
}

static bool waveform(void)
{
    CHECK(clock_on(DAC_GCLK_ID));
    DAC_REGS->DAC_CTRLB=DAC_CTRLB_REFSEL_VDDANA|DAC_CTRLB_EOEN_Msk;
    DAC_REGS->DAC_CTRLA=DAC_CTRLA_ENABLE_Msk;
    WAIT(!DAC_REGS->DAC_SYNCBUSY);

    unsigned ctrl=DMAC_BTCTRL_BEATSIZE_HWORD|DMAC_BTCTRL_SRCINC_Msk;
    transfer(base,ctrl,8,pattern+8,&DAC_REGS->DAC_DATA,&second);
    transfer(&second,ctrl,8,pattern+16,&DAC_REGS->DAC_DATA,base);
    channel(0,TC0_DMAC_ID_MC0,false);
    CHECK(timer(0,0,0,4096,false));
    mux(2,MUX_PA02B_DAC_VOUT,false);
    return true;
}

static bool edges(void)
{
    CHECK(clock_on(EIC_GCLK_ID));
    if (APP==CAPTURE) {
        const unsigned trig[]={TC0_DMAC_ID_MC0,TC1_DMAC_ID_MC0,TC2_DMAC_ID_MC0,TC3_DMAC_ID_MC0};
        CHECK(clock_on(TC2_GCLK_ID));
        for(unsigned i=0;i<4;i++) {
            mux(16+i,0,true);
            route(i,EVENT_ID_GEN_EIC_EXTINT_0+i,EVENT_ID_USER_TC0_EVU+i);
            transfer(base+i,DMAC_BTCTRL_BEATSIZE_HWORD|DMAC_BTCTRL_SRCINC_Msk|
                     DMAC_BTCTRL_DSTINC_Msk,2,timers[i]->TC_CC+2,capture[i]+2,base+i);
            channel(i,trig[i],true);
            CHECK(timer(i,TC_CTRLA_CAPTEN0_Msk|TC_CTRLA_CAPTEN1_Msk|TC_CTRLA_PRESCALER_DIV16,
                        TC_EVCTRL_TCEI_Msk|TC_EVCTRL_EVACT_PPW,0,false));
        }
        EIC_REGS->EIC_CONFIG0=EIC_CONFIG0_SENSE0_HIGH|EIC_CONFIG0_SENSE1_HIGH|
                              EIC_CONFIG0_SENSE2_HIGH|EIC_CONFIG0_SENSE3_HIGH;
        EIC_REGS->EIC_EVCTRL=15;
    } else {
        mux(16,MUX_PA16A_EIC_EXTINT0,true);
        EIC_REGS->EIC_CONFIG0=EIC_CONFIG0_SENSE0_RISE;
        EIC_REGS->EIC_EVCTRL=1;
        route(0,EVENT_ID_GEN_EIC_EXTINT_0,EVENT_ID_USER_TC0_EVU);
        if (APP==LEASE) {
            CHECK(timer(0,TC_CTRLA_PRESCALER_DIV64,
                  TC_EVCTRL_MCEO0_Msk|TC_EVCTRL_TCEI_Msk|TC_EVCTRL_EVACT_RETRIGGER,8000,false));
            EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_CCL_LUTIN_0]=EVSYS_USER_CHANNEL(1);
            route(1,EVENT_ID_GEN_TC0_MC_0,EVENT_ID_USER_CCL_LUTIN_1);
        } else {
            /* Count external edges in 8-bit mode. PER=3 wraps on edge four. */
            tc_count8_registers_t *div=&TC0_REGS->COUNT8;
            div->TC_CTRLA=TC_CTRLA_MODE_COUNT8;
            div->TC_EVCTRL=TC_EVCTRL_OVFEO_Msk|TC_EVCTRL_TCEI_Msk|TC_EVCTRL_EVACT_COUNT;
            div->TC_PER=3;
            WAIT(!div->TC_SYNCBUSY);
            div->TC_CTRLA=TC_CTRLA_MODE_COUNT8|TC_CTRLA_ENABLE_Msk;
            WAIT(!div->TC_SYNCBUSY);
            CHECK(timer(1,TC_CTRLA_PRESCALER_DIV64,TC_EVCTRL_TCEI_Msk|TC_EVCTRL_EVACT_START|
                        TC_EVCTRL_MCEO0_Msk|TC_EVCTRL_MCEO1_Msk,5000,true));
            timers[1]->TC_CC[1]=1999;
            WAIT(!timers[1]->TC_SYNCBUSY);
            timers[1]->TC_CTRLBSET=TC_CTRLBSET_ONESHOT_Msk;
            WAIT(!timers[1]->TC_SYNCBUSY);
            route(1,EVENT_ID_GEN_TC0_OVF,EVENT_ID_USER_TC1_EVU);
            route(2,EVENT_ID_GEN_TC1_MC_1,EVENT_ID_USER_CCL_LUTIN_0);
            route(3,EVENT_ID_GEN_TC1_MC_0,EVENT_ID_USER_CCL_LUTIN_1);
        }
        CHECK(latch(false));
    }
    EIC_REGS->EIC_CTRLA=EIC_CTRLA_ENABLE_Msk;
    WAIT(!EIC_REGS->EIC_SYNCBUSY);
    return true;
}

bool bringup(void)
{
    MCLK_REGS->MCLK_APBAMASK|=MCLK_APBAMASK_GCLK_Msk|MCLK_APBAMASK_PM_Msk|MCLK_APBAMASK_EIC_Msk;
    MCLK_REGS->MCLK_APBBMASK|=MCLK_APBBMASK_PORT_Msk;
    MCLK_REGS->MCLK_APBCMASK|=MCLK_APBCMASK_AC_Msk|MCLK_APBCMASK_CCL_Msk|
        MCLK_APBCMASK_EVSYS_Msk|MCLK_APBCMASK_TC0_Msk|MCLK_APBCMASK_TC1_Msk|
        MCLK_APBCMASK_TC2_Msk|MCLK_APBCMASK_TC3_Msk|MCLK_APBCMASK_DAC_Msk|MCLK_APBCMASK_ADC0_Msk;
    if(APP==THERMAL) return thermostat();
    CHECK(clock_on(TC0_GCLK_ID)); /* TC1 shares this channel. */
    if(APP==CAPTURE || APP==WAVE || APP==RECORDER) {
        MCLK_REGS->MCLK_AHBMASK|=MCLK_AHBMASK_DMAC_Msk;
        if(DMAC_REGS->DMAC_CTRL&DMAC_CTRL_DMAENABLE_Msk) return false;
        dma_owned=true;
        DMAC_REGS->DMAC_BASEADDR=(uintptr_t)base;
        DMAC_REGS->DMAC_WRBADDR=(uintptr_t)writeback;
        DMAC_REGS->DMAC_CTRL=DMAC_CTRL_DMAENABLE_Msk|DMAC_CTRL_LVLEN0_Msk;
    }
    if(APP==WAVE) return waveform();
    if(APP==RECORDER) return recorder();
    return edges();
}

int main(void)
{
    lab_status=0;
    bool ok=bringup();
    if(ok) lab_status=0x600d0000|APP;
    else {
        if(!lab_status) lab_status=0xe0000000;
        if(dma_owned) DMAC_REGS->DMAC_CTRL=0;
        PORT_REGS->GROUP[0].PORT_DIRCLR=(1u<<2)|(1u<<7);
        PORT_REGS->GROUP[0].PORT_PINCFG[2]=0;
        PORT_REGS->GROUP[0].PORT_PINCFG[7]=0;
    }
    PM_REGS->PM_SLEEPCFG=PM_SLEEPCFG_SLEEPMODE_IDLE;
    for (;;) __asm__ volatile("dsb\n wfi" ::: "memory");
}
