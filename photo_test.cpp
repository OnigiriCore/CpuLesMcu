#include "VPhotoFinish.h"
#include <cstdio>
#include <cstdlib>
#include <cstdint>

static VPhotoFinish dut;
static unsigned long long ticks;
static unsigned tick(unsigned x, bool step=false, bool clear=false){
    dut.clear=clear; dut.step=step;
    dut.d0=x&1; dut.d1=x>>1&1; dut.d2=x>>2&1;
    dut.d3=x>>3&1; dut.d4=x>>4&1; dut.d5=x>>5&1;
    dut.CLK=0; dut.eval(); dut.CLK=1; dut.eval();
    ++ticks;
    return dut.q0 | dut.q1<<1 | dut.q2<<2 | dut.q3<<3 | dut.q4<<4 |
        dut.q5<<5 | dut.ready<<6 | dut.first<<7;
}
static void expect(unsigned actual,unsigned wanted){
    if(actual!=wanted){
        std::fprintf(stderr,"clock %llu got %02x expected %02x\n",ticks,actual,wanted);
        std::exit(1);
    }
}
int main(){
    // Drop an unfinished trace, including STEP high across the last sample.
    for(unsigned stop=0;stop<=4;stop++){
        expect(tick(63,1,1),0);
        for(unsigned j=0;j<stop;j++) expect(tick(63,1),j==3?255:0);
        expect(tick(17,1,1),0);
        for(unsigned j=0;j<16;j++) expect(tick(0,j&1),0);
    }
    // Compare against an independently indexed array, including every tie.
    unsigned traces=0;
    for(unsigned id=1u<<18;id<(1u<<24);++id){
        const unsigned ref[]={id>>18,id>>12&63,id>>6&63,id&63};
        expect(tick(63,1,1),0);
        for(unsigned j=0;j<3;j++) expect(tick(ref[j],j&1),0);
        expect(tick(ref[3],1),192+ref[0]);
        expect(tick(63,1),192+ref[0]);
        for(unsigned j=0;j<4;j++){
            const unsigned out=64+ref[j]+(j==0?128:0);
            expect(tick(63,0),out);
            expect(tick(0,1),64+ref[(j+1)%4]+(j==3?128:0));
        }
        ++traces;
    }
    std::printf("PASS %u traces, %llu clocks\n",traces,ticks);
}
