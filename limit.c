/* Active-high logic analyzer fixtures only, no driver, inverter or motor.
 * APP=2 manual fault latch (re-arm by reset), APP=4 cycle-by-cycle.
 * Every output is a high-side logic test point. No complementary pair. */
#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#if !defined(LOGIC_FIXTURE) || (APP!=2 && APP!=4)
#error "Select an isolated bench fixture"
#endif
/* Optional level-sensitive trip source. Q is set only by an ARM rise.
 * CMP1 asynchronously resets Q. Invert Q so reset inhibits PWM. */
#if defined(EDGE_ARM) && APP!=2
#error "ARM only applies to Tripwire"
#endif
#ifdef EDGE_ARM
#define AK_SOURCE (1ul<<31)
#define CK_SOURCE 31
#define ACCEPT 0
#else
#define AK_SOURCE (1ul<<28)
#define CK_SOURCE 27
#define ACCEPT 3
#endif
volatile uint32_t lab_status;
#define WAIT(c) do { uint32_t guard=200000ul; while(!(c)) if(!--guard) { \
    lab_status=0xe0000000ul|__LINE__; return false; } } while(0)

#if defined(__dsPIC33AK512MPS512__)
#pragma config JTAGEN = OFF
#pragma config WDTEN = SW
/* Use reset CPU clock. VCO1 = FRC * 125. VCO divider 1 gives /2.
 * CLKGEN7 supplies DAC. Use undivided peripheral bus clock for PWM. */
static bool start_clock(void)
{
    PLL1CONbits.ON=1;
    PLL1CONbits.NOSC=1;
    PLL1CONbits.OSWEN=1;
    WAIT(!PLL1CONbits.OSWEN);
    PLL1DIVbits.PLLPRE=1;
    PLL1DIVbits.PLLFBDIV=125;
    PLL1DIVbits.POSTDIV1=5;
    PLL1DIVbits.POSTDIV2=1;
    PLL1CONbits.PLLSWEN=1;
    WAIT(!PLL1CONbits.PLLSWEN);
    PLL1CONbits.FOUTSWEN=1;
    WAIT(!PLL1CONbits.FOUTSWEN);
    VCO1DIV=0;
    VCO1DIVbits.INTDIV=1;
    PLL1CONbits.DIVSWEN=1;
    WAIT(!PLL1CONbits.DIVSWEN);
    CLK7CONbits.ON=1;
    CLK7DIV=0;
    CLK7CONbits.DIVSWEN=1;
    WAIT(!CLK7CONbits.DIVSWEN);
    CLK7CONbits.NOSC=7;
    CLK7CONbits.OSWEN=1;
    WAIT(!CLK7CONbits.OSWEN && CLK7CONbits.CLKRDY && PLL1CONbits.CLKRDY);
    return true;
}
#define SETUP(g) do { \
    PG##g##CON=0; PG##g##CONbits.CLKSEL=1; \
    PG##g##IOCON1=0; PG##g##IOCON2=0; \
    PG##g##PER=8000ul<<4; PG##g##DC=2000ul<<4; \
    if(APP==2) { PG##g##F1PCI1=0; PG##g##F1PCI2=AK_SOURCE; \
        PG##g##F1PCI1bits.ACP=ACCEPT; PG##g##F1PCI1bits.TERM=0; } \
    else { PG##g##CLPCI1=0; PG##g##CLPCI2=1ul<<28; \
        PG##g##CLPCI1bits.ACP=3; PG##g##CLPCI1bits.TERM=1; } \
    PG##g##IOCON1bits.PENH=1; \
} while(0)

static bool launch(void)
{
    if (!start_clock()) return false;
    _TRISA2=1; _ANSELA2=1;
    DAC1CMP=0; /* CMP1A positive, DAC1 negative */
    DAC1DATbits.DACDAT=2048;
    DAC1CONbits.DACEN=1;
    DACCTRL1bits.ON=1;
#ifdef EDGE_ARM
    _TRISF0=1; _ANSELF0=0;
    if (_RF0) return false;
    RPCONbits.IOLOCK=0;
    _CLCINAR=81; _RP141R=53; /* RF0 to CLCINA, CMP1 to virtual pin 12 */
    RPCONbits.IOLOCK=1;
    if (_CLCINAR!=81 || _RP141R!=53) return false;
    CLC1CON=0;
    CLC1SEL=0x604; /* DS1=CLCINA, DS3=RPV12 */
    CLC1GLS=0x00200002;
    CLC1CON=0x00028024; /* D high, inverted Q, mode 4, ON */
#endif
    PCLKCONbits.MCLKSEL=0;
    SETUP(1);
#if APP==2
    SETUP(2); SETUP(3); SETUP(4); SETUP(5); SETUP(6); SETUP(7); SETUP(8);
#endif
    /* Keep gate power disconnected. Inject low before releasing outputs. */
    for (volatile unsigned i=0;i<4096;i++) { }
    if (DAC1CMPbits.CMPSTAT) return false;
#ifdef EDGE_ARM
    if (_RF0 || !CLC1CONbits.LCOUT) return false;
#endif
    LATD &= ~0x0004u;
    TRISD &= ~0x0004u;
#if APP==2
    LATD &= ~0x0221u; LATC &= ~0x140cu;
    TRISD &= ~0x0221u; TRISC &= ~0x140cu;
    PG2CONbits.ON=1; PG3CONbits.ON=1; PG4CONbits.ON=1;
    PG5CONbits.ON=1; PG6CONbits.ON=1; PG7CONbits.ON=1; PG8CONbits.ON=1;
#endif
    PG1CONbits.ON=1;
    return true;
}
#elif defined(__dsPIC33CK256MP508__)
#pragma config FNOSC = FRC
#pragma config IESO = OFF
#pragma config POSCMD = NONE
#pragma config FWDTEN = ON_SW
#pragma config JTAGEN = OFF
static bool launch(void)
{
    _TRISA0=1; _ANSELA0=1;
    ACLKCON1bits.FRCSEL=1;
    ACLKCON1bits.APLLPRE=1;
    APLLFBD1bits.APLLFBDIV=125;
    APLLDIV1bits.APOST1DIV=2;
    APLLDIV1bits.APOST2DIV=1;
    ACLKCON1bits.APLLEN=1;
    DACCTRL1Lbits.CLKSEL=0;
    DACCTRL1Lbits.CLKDIV=0;
    DAC1CONLbits.INSEL=0;
    DAC1DATHbits.DACDAT=2048;
    DAC1CONLbits.DACEN=1;
    DACCTRL1Lbits.DACON=1;
    WAIT(ACLKCON1bits.APLLCK);
    PCLKCONbits.MCLKSEL=0;
#ifdef EDGE_ARM
    _TRISB7=1; _ANSELB7=0;
    if (_RB7) return false;
    _CLCINAR=39; /* reset-unlocked PPS, RB7 */
    if (_CLCINAR!=39) return false;
    CLC1CONL=0; CLC1CONH=2;
    CLC1SEL=0x20; /* DS1=CLCINA, DS2=CMP1 */
    CLC1GLSL=2; CLC1GLSH=8;
    CLC1CONL=0x8024;
#endif
    PG1CONL=0;
    PG1CONLbits.CLKSEL=1;
    PG1PER=8000;
    PG1DC=2000;
    PG1IOCONL=0;
    PG1IOCONH=0;
    if (APP==2) {
        PG1FPCIL=0; PG1FPCIH=0;
        PG1FPCILbits.PSS=CK_SOURCE;
        PG1FPCIHbits.ACP=ACCEPT;
    } else {
        PG1CLPCIL=0; PG1CLPCIH=0;
        PG1CLPCILbits.PSS=27;
        PG1CLPCILbits.TERM=1;
        PG1CLPCIHbits.ACP=3;
    }
    for (volatile unsigned i=0;i<4096;i++) { }
    if (DAC1CONLbits.CMPSTAT) return false;
#ifdef EDGE_ARM
    if (_RB7 || !CLC1CONLbits.LCOUT) return false;
#endif
    _LATB14=0; _TRISB14=0;
    PG1IOCONHbits.PENH=1;
    PG1CONLbits.ON=1;
    return true;
}
#else
#error "Wrong device"
#endif

int main(void)
{
    if(launch()) lab_status=0x600d0000ul|APP;
    else if(!lab_status) lab_status=0xe0000000ul;
    for (;;) __asm__ volatile("pwrsav #1");
}
