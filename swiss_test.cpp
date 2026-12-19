#include "VSwiss.h"
#include <cassert>
#include <cstdio>
#include <random>
int main(){
    VSwiss v;
    std::mt19937 r(35);
    auto tick=[&](int cs,int s,int d){
        v.csn=cs; v.sck=s; v.mosi=d; v.CLK=0; v.eval(); v.CLK=1; v.eval();
    };
    auto pins=[&](){
        int g=v.q0+2*v.q1+4*v.q2+8*v.q3+16*v.q4+32*v.q5;
#ifdef WIDE
        g+=64*v.q6+128*v.q7+256*v.q8;
#endif
        return g;
    };
    tick(1,0,0);
    int last=pins(),pa=0,pb=0;
    unsigned char f[16];
    int frames=0;
    while(fread(f,1,16,stdin)==16){
        int n=128;
#ifdef CHECKED
        if(frames%2) n=frames%4==1 ? (r()%128) : (129+r()%400);
#endif
        for(int i=0;i<n;i++){
            int b=i<128 ? ((f[i/8]>>(7-i%8))&1) : (r()&1);
            for(int s=0;s<=1;s++) for(int k=1+(r()%4);k;k--){
                tick(0,s,b); assert(pins()==last);
            }
        }
        tick(0,0,0);
        if(n==128){
#ifdef WIDE
            last=((f[12]&1)<<8)|f[13];
#else
            last=f[13]&63;
#endif
#ifdef CHECKED
            pa=f[2]&240; pb=f[4]&240;
#else
            pa=f[2]; pb=f[4];
#endif
        }
        int a=0,b=0;
        for(int i=0;i<256;i++){
            tick(1,0,0); assert(pins()==last); a+=v.p1; b+=v.p2;
        }
        assert(a==pa && b==pb); frames++;
    }
    assert(frames==4096);
    printf("%d frames passed\n",frames);
}
