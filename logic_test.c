/* Compile the production parser and gate tables against a register double.
 * DFP pin assignments are read separately from cook.py's CSV. */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#define HOST_TEST 1
#include "pin_lab.c"
#include "tiny_lab.c"

static unsigned gates(const uint8_t *cell,unsigned inputs,unsigned locked)
{
    unsigned y=0;
    for(unsigned g=0;g<4;g++) {
        unsigned v=0;
        for(unsigned j=0;j<4;j++) {
            unsigned sel=cell[j];
            assert(sel<3 || sel==FEEDBACK);
            unsigned x=sel==FEEDBACK?locked:((inputs>>sel)&1);
            v|=(cell[g+4]>>(2*j+x))&1;
        }
        y|=v<<g;
    }
    return y^(cell[8]&15);
}

static void tiny(void)
{
    assert(cells[0][9]==0x84 && cells[1][9]==0x82);
    assert(cells[0][8]&128);
    assert(!(cells[1][8]&128));
    for(unsigned history=0;history<32768;history++) {
        unsigned q=0,lock=1,prev=0,clock=0;
        for(unsigned step=0;step<5;step++) {
            unsigned in=(history>>(3*step))&7,req=in&1;
            unsigned g=gates(cells[0],in,!q);
            assert(!(g&8));
            if(g&4) q=0;
            else if((g&1)&&!clock) q=(g>>1)&1;
            clock=g&1;
            if(!(in&2)||(in&4)) lock=1;
            else if(req&&!prev) lock=0;
            prev=req;
            assert((!q)==lock);
            assert((gates(cells[1],in,!q)==15)==(req&&!lock&&(in&2)&&!(in&4)));
        }
    }
}

static unsigned bank[PIN_WIDTH],bit[PIN_WIDTH];
static void read_map(const char *file)
{
    FILE *f=fopen(file,"r");
    assert(f);
    char line[160],p;
    unsigned k,b,n=0;
    while(fgets(line,sizeof line,f)) {
        if(sscanf(line,"D%u,R%c%u,",&k,&p,&b)!=3) continue;
        assert(k<PIN_WIDTH && p>='A' && p<='H' && b<16 && bit[k]==0);
        bank[k]=p-'A'; bit[k]=1u<<b;
        assert(map[k].bank==bank[k] && map[k].bit==bit[k]);
        n++;
    }
    assert(n==PIN_WIDTH);
    fclose(f);
}

static uint32_t rng=73;
static unsigned next(void)
{
    rng=1664525*rng+1013904223;
    return rng>>31;
}

int main(int argc,char **argv)
{
    assert(argc==2);
    tiny();
    if (!strcmp(argv[1],"--interlock")) {
        printf("PASS 32768 interlock histories, CLC feedback %u\n",FEEDBACK);
        return 0;
    }
    setup();
    read_map(argv[1]);
    unsigned dir[PIN_WIDTH]={0},data[PIN_WIDTH]={0},input[PIN_WIDTH];
    unsigned packet[BITS+10];
    for(int i=0;i<8;i++) tris[i]=lat[i]=0xaaaaaaaa;
    sample(128);
    sample(0);
    assert(!oe);
    for(unsigned t=0;t<1000;t++) {
        unsigned op=t%13==1?0xa4:0xa5;
        unsigned len=t<BITS?t:t%13==2?BITS+10:BITS;
        bool kill=t%29==7, high=t%11==5;
        for(unsigned i=0;i<8;i++) packet[i]=(op>>(7-i))&1;
        for(unsigned i=8;i<BITS+10;i++) packet[i]=next();
        for(unsigned j=0;j<PIN_WIDTH;j++) {
            input[j]=next();
            if(input[j]) port[bank[j]]|=bit[j];
            else port[bank[j]]&=~bit[j];
        }
        unsigned old=accepted;
        sample(4); sample(0);
        for(unsigned i=0;i<len;i++) {
            if(kill && i==len/2) sample(128);
            if(!kill || i<len/2) {
                assert(oe && tx==(i<PIN_WIDTH?input[PIN_WIDTH-1-i]:0));
            } else assert(!oe);
            sample(packet[i]); sample(2|packet[i]); sample(2|packet[i]);
            if(i+1<len || !high) sample(packet[i]);
            for(unsigned j=0;j<8;j++) port[j]^=0xffff;
            assert(accepted==old);
        }
        sample(high?6:4);
        bool good=op==0xa5 && len==BITS && !kill && !high;
        assert(!oe && accepted==old+good);
        for(unsigned j=0;j<PIN_WIDTH;j++) {
            unsigned k=8+PIN_WIDTH-1-j;
            if(kill && len) dir[j]=data[j]=0;
            if(good && packet[k]) {
                dir[j]=packet[k+PIN_WIDTH];
                data[j]=packet[k+2*PIN_WIDTH];
            }
            assert((!(tris[bank[j]]&bit[j]))==dir[j]);
            assert(!!(lat[bank[j]]&bit[j])==data[j]);
        }
        for(unsigned i=0;i<COUNT;i++) {
            unsigned unused=~(unsigned)banks[i].mask;
            assert(((tris[i]^0xaaaaaaaa)&unused)==0);
            assert(((lat[i]^0xaaaaaaaa)&unused)==0);
        }
    }
    printf("PASS %u lanes: 1000 frames (%u accepted), CLC feedback %u\n",
           PIN_WIDTH,(unsigned)accepted,FEEDBACK);
}
