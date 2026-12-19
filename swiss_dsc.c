/* Reset-only, exclusive logic fixture. No gate drive. See Swiss.md. */
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#ifndef LOGIC_FIXTURE
#error "Read Swiss.md first"
#endif
/* Optional local pulse truncation with the same SPI frame. Clock and
 * comparator setup follows pwm_lab.c. Keep the input low at reset. */
#ifdef SWISS_LIMIT
#define WAIT(test) do { uint32_t steps=200000; while(!(test)) if(!--steps) return false; } while(0)
#if defined(__dsPIC33AK512MPS512__)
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
static bool threshold(void)
{
    if (!start_clock()) return false;
    _TRISA2=1; _ANSELA2=1;
    DAC1CMP=0; /* CMP1A positive, DAC1 negative */
    DAC1DATbits.DACDAT=2048;
    DAC1CONbits.DACEN=1;
    DACCTRL1bits.ON=1;
    for(volatile unsigned k=0;k<4096;k++) { }
    return !DAC1CMPbits.CMPSTAT;
}
#define LIMIT(n) do { PG##n##CLPCI2=1ul<<28; PG##n##CLPCI1bits.ACP=3; PG##n##CLPCI1bits.TERM=1; } while(0)
#else
static bool threshold(void)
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
    for(volatile unsigned k=0;k<4096;k++) { }
    return !DAC1CONLbits.CMPSTAT;
}
#define LIMIT(n) do { PG##n##CLPCILbits.PSS=27; PG##n##CLPCILbits.TERM=1; PG##n##CLPCIHbits.ACP=3; } while(0)
#endif
#else
#define LIMIT(n) ((void)0)
#define threshold() true
#endif
static volatile uint16_t frame[8] __attribute__((aligned(4)));
volatile uint16_t swiss_ready;
#if defined(__dsPIC33AK512MPS512__)
#pragma config JTAGEN = OFF
#pragma config WDTEN = SW
#define DMA(n,t,s,d,c,i) do { \
 DMA##n##CH=0; DMA##n##SRC=(uintptr_t)(s); DMA##n##DST=(uintptr_t)(d); \
 DMA##n##CNT=(c); DMA##n##SELbits.CHSEL=(t); DMA##n##CHbits.SIZE=1; \
 DMA##n##CHbits.DAMODE=(i); DMA##n##CHbits.TRMODE=1; \
 DMA##n##CHbits.RELOADS=1; DMA##n##CHbits.RELOADD=1; DMA##n##CHbits.RELOADC=1; \
 DMA##n##CHbits.CHEN=1; \
} while(0)
#define PG(n) do { \
 PG##n##CON=0; PG##n##CONbits.CLKSEL=1; PG##n##PER=0xfff0; \
 LIMIT(n); PG##n##DC=0; PG##n##EVT1bits.UPDTRG=1; PG##n##IOCON1bits.PENH=1; \
 PG##n##CONbits.ON=1; \
} while(0)
static void setup(void)
{
    ANSELF=0; TRISF|=7;
    if((PORTF&6)!=4) return;
    RPCONbits.IOLOCK=0;
    _SDI1R=81; _SCK1R=82; _SS1R=83; _INT1R=83;
    RPCONbits.IOLOCK=1;
    if(_SDI1R!=81 || _SCK1R!=82 || _SS1R!=83 || _INT1R!=83) return;
    SPI1CON1=_SPI1CON1_SSEN_MASK|_SPI1CON1_CKE_MASK|
             _SPI1CON1_MODE16_MASK|_SPI1CON1_DISSDO_MASK;
    SPI1IMSK=_SPI1IMSK_SPIRBFEN_MASK;
    _SPI1RXIE=0; _INT1IE=0; _INT1EP=0; _INT1IF=0; _SPI1RXIF=0;
    PCLKCONbits.MCLKSEL=0;
    ANSELA=0; LATA=0;
    if(!threshold()) return;
    PG(1); PG(2); PG(3); PG(4); PG(5); PG(6);
    DMACONbits.ON=1;
    DMALOW=(uintptr_t)frame; DMAHIGH=(uintptr_t)frame+sizeof frame-1;
    DMA(0,6,&SPI1BUF,frame,8,1);
    DMA(1,1,&frame[6],&LATA,1,0);
    DMA(2,1,&frame[1],&PG1DC,1,0);
    DMA(3,1,&frame[2],&PG2DC,1,0);
    DMA(4,1,&frame[3],&PG3DC,1,0);
    DMA(5,1,&frame[4],&PG4DC,1,0);
    DMA(6,1,&frame[5],&PG5DC,1,0);
    DMA(7,1,&frame[0],&PG6DC,1,0);
    SPI1CON1bits.ON=1;
    if(!SPI1CON1bits.ON || !DMA0CHbits.CHEN || (PORTF&6)!=4) return;
#ifdef SWISS_LIMIT
    TRISA=4;
#else
    TRISA=0;
#endif
    TRISC&=~0x000cu; TRISD&=~0x0225u;
    swiss_ready=1;
}
#elif defined(__dsPIC33CK256MP508__)
#pragma config FNOSC = FRC
#pragma config IESO = OFF
#pragma config POSCMD = NONE
#pragma config FWDTEN = ON_SW
#pragma config JTAGEN = OFF
#define DMA(n,t,s,d,c,i) do { \
 DMACH##n=0; DMASRC##n=(uintptr_t)(s); DMADST##n=(uintptr_t)(d); \
 DMACNT##n=(c); DMAINT##n=0; DMAINT##n##bits.CHSEL=(t); \
 DMACH##n##bits.SIZE=0; DMACH##n##bits.DAMODE=(i); \
 DMACH##n##bits.TRMODE=1; DMACH##n##bits.RELOAD=1; DMACH##n##bits.CHEN=1; \
} while(0)
#define PG(n) do { \
 PG##n##CONL=0; PG##n##CONLbits.CLKSEL=1; PG##n##PER=0xfff8; \
 LIMIT(n); PG##n##DC=0; PG##n##EVTLbits.UPDTRG=1; PG##n##IOCONHbits.PENH=1; \
 PG##n##CONLbits.ON=1; \
} while(0)
static void setup(void)
{
    TRISD|=0x38;
    if((PORTD&0x30)!=0x20) return;
    __builtin_write_RPCON(0);
    _SDI1R=67; _SCK1R=68; _SS1R=69; _INT1R=69;
    __builtin_write_RPCON(0x0800);
    if(_SDI1R!=67 || _SCK1R!=68 || _SS1R!=69 || _INT1R!=69) return;
    SPI1CON1L=_SPI1CON1L_SSEN_MASK|_SPI1CON1L_CKE_MASK|
              _SPI1CON1L_MODE16_MASK|_SPI1CON1L_DISSDO_MASK;
    SPI1IMSKL=_SPI1IMSKL_SPIRBFEN_MASK;
    _SPI1RXIE=0; _INT1IE=0; _INT1EP=0; _INT1IF=0; _SPI1RXIF=0;
    PCLKCONbits.MCLKSEL=0;
    ANSELC=0; LATC=0;
    if(!threshold()) return;
    PG(1); PG(2);
    DMACONbits.DMAEN=1; DMAL=(uintptr_t)frame; DMAH=(uintptr_t)frame+sizeof frame-1;
    DMA(0,2,&SPI1BUFL,frame,8,1);
    DMA(1,8,&frame[6],&LATC,1,0);
    DMA(2,8,&frame[1],&PG1DC,1,0);
    DMA(3,8,&frame[2],&PG2DC,1,0);
    SPI1CON1Lbits.SPIEN=1;
    if(!SPI1CON1Lbits.SPIEN || !DMACH0bits.CHEN || (PORTD&0x30)!=0x20) return;
    TRISC=0; TRISB&=~0x5000u;
    swiss_ready=1;
}
#else
#error "Unsupported device"
#endif
int main(void)
{
    setup();
    for(;;) __builtin_pwrsav(1);
}
