/* PIC32CM1216MC00048. Reset-only isolated logic fixtures. DS60001638E.
 * No programmer, board drivers, interrupts or motor connections. */
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include "pio/pic32cm1216mc00048.h"
#ifndef LOGIC_FIXTURE
#error "Bare MCU with probes only"
#endif
enum {PINS=1, PWM8, VOLTS, SERIAL, TRACK, PAIR, WALK, STEP, CHANGE};
_Static_assert(APP>=PINS && APP<=CHANGE,"APP");
#define CHECK(x) do {if(!(x))return false;}while(0)
#define WAIT(x) do {unsigned n=100000;while(!(x))if(!--n)return false;}while(0)
#define A (&PORT_REGS->GROUP[0])
#define B (&PORT_REGS->GROUP[1])
#define MA 0x1bffffffu
#define MB 0x00c00f0cu
#define SPI_MASK 0xe00u
#define D DMAC_REGS
#define SP (&SERCOM0_REGS->SPIS)
#define S DMAC_BTCTRL_SRCINC_Msk
#define T DMAC_BTCTRL_DSTINC_Msk
#define H DMAC_BTCTRL_BEATSIZE_HWORD
#define W DMAC_BTCTRL_BEATSIZE_WORD
#define BEAT DMAC_CHCTRLB_TRIGACT_BEAT
#define EVENT (DMAC_CHCTRLB_EVIE_Msk|DMAC_CHCTRLB_EVACT_TRIG)
typedef struct {uint16_t ctrl,n;uint32_t src,dst,next;} Desc;
_Static_assert(sizeof(Desc)==16,"stride");
static Desc base[12] __attribute__((aligned(16)));
volatile Desc wb[12] __attribute__((aligned(16)));
volatile uint32_t ready;
static volatile uint32_t frame[8];
volatile uint16_t records[2][APP==PAIR?2048:1];
static uint32_t walk[2][36];
static uint16_t staircase[]={0,128,256,384,512,640,768,896,1023,896,768,640,512,384,256,128};
static void pin(unsigned i,unsigned f,bool input){
    A->PORT_DIRCLR=1u<<i;
    unsigned shift=(i&1)*4;
    A->PORT_PMUX[i/2]=(A->PORT_PMUX[i/2]&~(15u<<shift))|(f<<shift);
    A->PORT_PINCFG[i]=PORT_PINCFG_PMUXEN_Msk|(input?PORT_PINCFG_INEN_Msk:0);
}
static bool clock_on(unsigned id){
    GCLK_REGS->GCLK_PCHCTRL[id]=GCLK_PCHCTRL_GEN_GCLK0|GCLK_PCHCTRL_CHEN_Msk;
    WAIT(GCLK_REGS->GCLK_PCHCTRL[id]&GCLK_PCHCTRL_CHEN_Msk);
    return true;
}
static void connect(unsigned generator,unsigned user){
    EVSYS_REGS->EVSYS_CHANNEL[0]=EVSYS_CHANNEL_PATH_ASYNCHRONOUS|EVSYS_CHANNEL_EVGEN(generator);
    EVSYS_REGS->EVSYS_USER[user]=EVSYS_USER_CHANNEL(1);
}
static void arm(unsigned i,unsigned ctl,unsigned n,const volatile void *s,volatile void *t,
                unsigned trigger,bool repeat){
    base[i]=(Desc){ctl|DMAC_BTCTRL_VALID_Msk,n,(uintptr_t)s,(uintptr_t)t,
        repeat?(uintptr_t)&base[i]:0};
    D->DMAC_CHID=i;
    D->DMAC_CHCTRLB=trigger;
    __DMB();
    D->DMAC_CHCTRLA=DMAC_CHCTRLA_ENABLE_Msk;
}
static void commit(unsigned i,unsigned ctl,unsigned n,unsigned offset,volatile void *dst){
    /* One completion event, one block. Incrementing pointers use end addresses. */
    EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_DMAC_CH_0+i]=EVSYS_USER_CHANNEL(1);
    arm(i,ctl,n,frame+offset,dst,EVENT|DMAC_CHCTRLB_TRIGACT_BLOCK,true);
}
static bool timer(unsigned period){
    CHECK(clock_on(TC0_GCLK_ID));
    tc_count16_registers_t *t=&TC0_REGS->COUNT16;
    t->TC_WAVE=TC_WAVE_WAVEGEN_MFRQ;
    t->TC_EVCTRL=TC_EVCTRL_MCEO0_Msk;
    t->TC_CC[0]=period-1;
    WAIT(!t->TC_SYNCBUSY);
    t->TC_CTRLA=TC_CTRLA_ENABLE_Msk;
    WAIT(!t->TC_SYNCBUSY);
    return true;
}
static bool dac(void){
    CHECK(clock_on(DAC_GCLK_ID));
    DAC_REGS->DAC_CTRLB=DAC_CTRLB_REFSEL_VDDANA|DAC_CTRLB_EOEN_Msk;
    DAC_REGS->DAC_CTRLA=DAC_CTRLA_ENABLE_Msk;
    WAIT(!DAC_REGS->DAC_SYNCBUSY);
    DAC_REGS->DAC_DATA=0;
    WAIT(!DAC_REGS->DAC_SYNCBUSY);
    pin(2,MUX_PA02B_DAC_VOUT,false);
    return true;
}
static bool adc(unsigned i){
    CHECK(clock_on(i?ADC1_GCLK_ID:ADC0_GCLK_ID));
    adc_registers_t *a=i?ADC1_REGS:ADC0_REGS;
    unsigned cal=OTP5_FUSES_REGS->FUSES_OTP5_WORD_0>>(6*i);
    a->ADC_CALIB=ADC_CALIB_BIASCOMP(cal>>3)|ADC_CALIB_BIASREFBUF(cal);
    a->ADC_CTRLB=ADC_CTRLB_PRESCALER_DIV8;
    a->ADC_REFCTRL=ADC_REFCTRL_REFSEL_INTVCC2;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_INPUTCTRL=(i?ADC_INPUTCTRL_MUXPOS_AIN10:ADC_INPUTCTRL_MUXPOS_AIN4)|ADC_INPUTCTRL_MUXNEG_GND;
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_SAMPCTRL=ADC_SAMPCTRL_OFFCOMP_Msk;
    WAIT(!a->ADC_SYNCBUSY);
#ifdef AVG4
    /* Candidate only: check MC00 averaging latency, resolution and ADJRES. */
    _Static_assert(APP==PAIR,"AVG4 requires ADC pair");
    a->ADC_AVGCTRL=ADC_AVGCTRL_SAMPLENUM(2)|ADC_AVGCTRL_ADJRES(2);
    WAIT(!a->ADC_SYNCBUSY);
    if(a->ADC_AVGCTRL!=(ADC_AVGCTRL_SAMPLENUM(2)|ADC_AVGCTRL_ADJRES(2)))return false;
    a->ADC_CTRLC=ADC_CTRLC_RESSEL_16BIT;
#else
    a->ADC_CTRLC=ADC_CTRLC_R2R_Msk|(APP==PAIR?ADC_CTRLC_RESSEL_12BIT:ADC_CTRLC_RESSEL_10BIT);
#endif
    WAIT(!a->ADC_SYNCBUSY);
    a->ADC_EVCTRL=ADC_EVCTRL_STARTEI_Msk;
    a->ADC_CTRLA=ADC_CTRLA_ENABLE_Msk;
    WAIT(!a->ADC_SYNCBUSY);
    return true;
}
static bool pwm(tcc_registers_t *t){
    t->TCC_WAVE=TCC_WAVE_WAVEGEN_NPWM;
    WAIT(!t->TCC_SYNCBUSY);
    t->TCC_PER=4095;
    WAIT(!t->TCC_SYNCBUSY);
    t->TCC_CTRLA=TCC_CTRLA_ENABLE_Msk;
    WAIT(!t->TCC_SYNCBUSY);
    return true;
}
static bool spi(void){
    CHECK(clock_on(SERCOM0_GCLK_ID_CORE));
    pin(9,MUX_PA09C_SERCOM0_PAD1,true);
    pin(10,MUX_PA10C_SERCOM0_PAD2,true);
    pin(11,MUX_PA11C_SERCOM0_PAD3,true);
    CHECK((A->PORT_IN&SPI_MASK&~(1u<<11))==(1u<<10));
    SP->SERCOM_CTRLA=SERCOM_SPIS_CTRLA_MODE_SPI_SLAVE|SERCOM_SPIS_CTRLA_DIPO_PAD3;
    SP->SERCOM_CTRLB=SERCOM_SPIS_CTRLB_RXEN_Msk;
    WAIT(!SP->SERCOM_SYNCBUSY);
    SP->SERCOM_CTRLA|=SERCOM_SPIS_CTRLA_ENABLE_Msk;
    WAIT(!SP->SERCOM_SYNCBUSY);
    return true;
}
static bool start(void){
    MCLK_REGS->MCLK_APBAMASK|=MCLK_APBAMASK_GCLK_Msk|MCLK_APBAMASK_PM_Msk|MCLK_APBAMASK_EIC_Msk;
    MCLK_REGS->MCLK_APBBMASK|=MCLK_APBBMASK_PORT_Msk;
    MCLK_REGS->MCLK_APBCMASK|=MCLK_APBCMASK_EVSYS_Msk|MCLK_APBCMASK_SERCOM0_Msk|
      MCLK_APBCMASK_SERCOM1_Msk|MCLK_APBCMASK_TC0_Msk|MCLK_APBCMASK_TCC0_Msk|
      MCLK_APBCMASK_TCC1_Msk|MCLK_APBCMASK_TCC2_Msk|MCLK_APBCMASK_DAC_Msk|
      MCLK_APBCMASK_ADC0_Msk|MCLK_APBCMASK_ADC1_Msk;
    MCLK_REGS->MCLK_AHBMASK|=MCLK_AHBMASK_DMAC_Msk;
    CHECK(!(D->DMAC_CTRL&DMAC_CTRL_DMAENABLE_Msk));
    D->DMAC_BASEADDR=(uintptr_t)base;
    D->DMAC_WRBADDR=(uintptr_t)wb;
    D->DMAC_CTRL=DMAC_CTRL_DMAENABLE_Msk|DMAC_CTRL_LVLEN0_Msk;
    if(APP==PINS || APP==WALK){
        A->PORT_OUTCLR=MA; B->PORT_OUTCLR=MB;
        A->PORT_DIRSET=MA&~(APP==PINS?SPI_MASK:0u); B->PORT_DIRSET=MB;
    }
    if(APP<=SERIAL){
        unsigned len=0;
        if(APP!=SERIAL)connect(EVENT_ID_GEN_DMAC_CH_0,EVENT_ID_USER_DMAC_CH_1);
        if(APP==PINS){
            len=8;
            commit(1,W,1,0,&A->PORT_OUT);
            commit(2,W,1,1,&B->PORT_OUT);
        } else if(APP==PWM8){
            len=32;
            CHECK(clock_on(TCC0_GCLK_ID)); CHECK(clock_on(TCC2_GCLK_ID));
            CHECK(pwm(TCC0_REGS));CHECK(pwm(TCC1_REGS));CHECK(pwm(TCC2_REGS));
            pin(4,MUX_PA04E_TCC0_WO0,false); pin(5,MUX_PA05E_TCC0_WO1,false);
            pin(18,MUX_PA18F_TCC0_WO2,false); pin(19,MUX_PA19F_TCC0_WO3,false);
            pin(6,MUX_PA06E_TCC1_WO0,false); pin(7,MUX_PA07E_TCC1_WO1,false);
            pin(12,MUX_PA12E_TCC2_WO0,false); pin(13,MUX_PA13E_TCC2_WO1,false);
            commit(1,W|S|T,4,4,TCC0_REGS->TCC_CCBUF+4);
            commit(2,W|S|T,2,6,TCC1_REGS->TCC_CCBUF+2);
            commit(3,W|S|T,2,8,TCC2_REGS->TCC_CCBUF+2);
        } else if(APP==VOLTS){
            len=2; CHECK(dac()); commit(1,H,1,0,&DAC_REGS->DAC_DATA);
        } else {
            CHECK(clock_on(SERCOM1_GCLK_ID_CORE));
            sercom_usart_int_registers_t *u=&SERCOM1_REGS->USART_INT;
            u->SERCOM_CTRLA=SERCOM_USART_INT_CTRLA_MODE_USART_INT_CLK|SERCOM_USART_INT_CTRLA_DORD_Msk;
            u->SERCOM_BAUD=35337;
            u->SERCOM_CTRLB=SERCOM_USART_INT_CTRLB_TXEN_Msk;
            WAIT(!u->SERCOM_SYNCBUSY);
            u->SERCOM_CTRLA|=SERCOM_USART_INT_CTRLA_ENABLE_Msk;
            WAIT(!u->SERCOM_SYNCBUSY);
            pin(16,MUX_PA16C_SERCOM1_PAD0,false);
            arm(0,0,1,&SP->SERCOM_DATA,&u->SERCOM_DATA,BEAT|DMAC_CHCTRLB_TRIGSRC(SERCOM0_DMAC_ID_RX),true);
        }
        if(len)arm(0,T|DMAC_BTCTRL_EVOSEL_BLOCK,len,&SP->SERCOM_DATA,(volatile uint8_t*)frame+len,
          BEAT|DMAC_CHCTRLB_EVOE_Msk|DMAC_CHCTRLB_TRIGSRC(SERCOM0_DMAC_ID_RX),true);
        return spi();
    }
    if(APP==CHANGE){
        static uint32_t flag=1u<<7;
        CHECK(clock_on(EIC_GCLK_ID));
        A->PORT_OUTCLR=flag; A->PORT_DIRSET=flag;
        pin(16,MUX_PA16A_EIC_EXTINT0,true);
        pin(17,MUX_PA17A_EIC_EXTINT1,true);
        EIC_REGS->EIC_CONFIG0=EIC_CONFIG0_SENSE0_BOTH|EIC_CONFIG0_SENSE1_RISE;
        EIC_REGS->EIC_EVCTRL=3;
        connect(EVENT_ID_GEN_EIC_EXTINT_0,EVENT_ID_USER_DMAC_CH_0);
        EVSYS_REGS->EVSYS_CHANNEL[1]=EVSYS_CHANNEL_PATH_ASYNCHRONOUS|EVSYS_CHANNEL_EVGEN(EVENT_ID_GEN_EIC_EXTINT_1);
        EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_DMAC_CH_1]=EVSYS_USER_CHANNEL(2);
        arm(0,W,1,&flag,&A->PORT_OUTSET,EVENT|BEAT,true);
        arm(1,W,1,&flag,&A->PORT_OUTCLR,EVENT|BEAT,true);
        EIC_REGS->EIC_CTRLA=EIC_CTRLA_ENABLE_Msk; WAIT(!EIC_REGS->EIC_SYNCBUSY);
        return true;
    }
    if(APP==STEP){
        CHECK(clock_on(EIC_GCLK_ID)); CHECK(dac());
        pin(16,MUX_PA16A_EIC_EXTINT0,true);
        EIC_REGS->EIC_CONFIG0=EIC_CONFIG0_SENSE0_RISE;
        EIC_REGS->EIC_EVCTRL=EIC_EVCTRL_EXTINTEO0_Msk;
        connect(EVENT_ID_GEN_EIC_EXTINT_0,EVENT_ID_USER_DMAC_CH_0);
        arm(0,H|S,16,staircase+16,&DAC_REGS->DAC_DATA,EVENT|BEAT,true);
        EIC_REGS->EIC_CTRLA=EIC_CTRLA_ENABLE_Msk;
        WAIT(!EIC_REGS->EIC_SYNCBUSY);
        return true;
    }
    if(APP==WALK){
        unsigned n=0;
        for(unsigned bank=0;bank<2;bank++)for(unsigned j=0;j<32;j++)
            if((bank?MB:MA)&(1u<<j))walk[bank][n++]=1u<<j;
        CHECK(n==36);
        connect(EVENT_ID_GEN_DMAC_CH_0,EVENT_ID_USER_DMAC_CH_1);
        arm(1,W|S,36,walk[1]+36,&B->PORT_OUT,EVENT|BEAT,true);
        arm(0,W|S|DMAC_BTCTRL_EVOSEL_BEAT,36,walk[0]+36,&A->PORT_OUT,
           BEAT|DMAC_CHCTRLB_EVOE_Msk|DMAC_CHCTRLB_TRIGSRC(TC0_DMAC_ID_MC0),true);
        return timer(40000);
    }
    pin(4,MUX_PA04B_ADC0_AIN4,false);
    CHECK(adc(0));
    connect(EVENT_ID_GEN_TC0_MC_0,EVENT_ID_USER_ADC0_START);
    if(APP==PAIR){
        pin(8,MUX_PA08B_ADC1_AIN10,false);
        CHECK(adc(1));
        EVSYS_REGS->EVSYS_USER[EVENT_ID_USER_ADC1_START]=EVSYS_USER_CHANNEL(1);
        arm(0,H|T,2048,&ADC0_REGS->ADC_RESULT,records[0]+2048,BEAT|DMAC_CHCTRLB_TRIGSRC(ADC0_DMAC_ID_RESRDY),false);
        arm(1,H|T,2048,&ADC1_REGS->ADC_RESULT,records[1]+2048,BEAT|DMAC_CHCTRLB_TRIGSRC(ADC1_DMAC_ID_RESRDY),false);
    } else {
        CHECK(dac());
        arm(0,H,1,&ADC0_REGS->ADC_RESULT,&DAC_REGS->DAC_DATA,BEAT|DMAC_CHCTRLB_TRIGSRC(ADC0_DMAC_ID_RESRDY),true);
    }
    return timer(4000);
}
int main(void){
    ready=0;
    if(start())ready=0x600d0000u+APP;
    else {
        if(D->DMAC_BASEADDR==(uintptr_t)base)D->DMAC_CTRL=0;
        A->PORT_DIRCLR=MA; B->PORT_DIRCLR=MB;
        for(unsigned i=0;i<=28;i++)if(MA&(1u<<i))A->PORT_PINCFG[i]=0;
        ready=0xe0000000u+APP;
    }
    PM_REGS->PM_SLEEPCFG=PM_SLEEPCFG_SLEEPMODE_IDLE;
    for(;;)__asm__ volatile("dsb\n wfi" ::: "memory");
}
