"""Execute six XC32 binaries until WFI. Model only reset MMIO and ready/stop handshakes."""
import struct
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR

DM, TC, EV, AC, CCL, ADC, DAC = (0x41006000,0x42003000,0x42000000,0x42005000,
                                  0x42005c00,0x42004400,0x42005400)
def check(ok, info):
    if not ok:
        raise ValueError(info)


def trial(path,n,stalled=False):
    cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    for address,length in [(0,0x20000),(0x20000000,0x4000),(0x40000000,0x4000),
                           (0x41000000,0x7000),(EV,0x6000)]:
        cpu.mem_map(address,length)
    cpu.mem_map(0xe000e000,4096)
    live="live" in path.name
    ack=True
    cpu.mem_map(0x806000,4096)
    cpu.mem_write(0x806020,b"\xd5")
    with path.open("rb") as f:
        elf=ELFFile(f)
        for s in elf.iter_segments():
            if s["p_type"]=="PT_LOAD":
                cpu.mem_write(s["p_vaddr"],s.data())
        sym={s.name:s["st_value"] for s in elf.get_section_by_name(".symtab").iter_symbols()}
    def rd(addr,size=4):
        return int.from_bytes(cpu.mem_read(addr,size),"little")
    def eq(addr,expected,size=4):
        check(rd(addr,size)==expected,(path,hex(addr),hex(rd(addr,size)),hex(expected)))
    triggers=[]
    def write(cpu,kind,addr,size,v,ctx):
        if addr==AC and v&2 and not stalled:
            cpu.mem_write(AC+8,b"\x03")
        if addr==TC+0x405 and v==64:
            cpu.mem_write(TC+0x40b,b"\x01")
        if addr==DM+0x44 and v>>24:
            if v>>24==1 and ack:
                cpu.mem_write(DM+0x4e,bytes([4]))
        elif addr==DM+0x44:
            triggers.append((rd(DM+0x3f,1),(v>>8)&63,(v>>22)&3))
    if stalled:
        for offset in (2,7,25):
            cpu.mem_write(0x41000040+offset,b"\x01")
    if stalled and n!=3:
        cpu.mem_write(TC+16,b"\x01")
    cpu.hook_add(UC_HOOK_MEM_WRITE,write)
    cpu.reg_write(UC_ARM_REG_SP,0x20004000)
    cpu.emu_start(sym["main"]|1,0x1fff0,count=2000000)
    pc=cpu.reg_read(UC_ARM_REG_PC)
    check(0xbf30 in (rd(pc-2,2),rd(pc,2)),("WFI",hex(pc)))
    eq(0x40000401,2,1)
    if stalled:
        check(rd(sym["lab_status"])>>28==14,"fail closed")
        eq(DM,0,2)
        eq(0x41000042,0,1)
        eq(0x41000047,0,1)
        eq(0x41000059,0,1)
        return
    eq(sym["lab_status"],0x600d0000|n)
    def event(ch,gen,user):
        eq(EV+32+4*ch,0x200+gen)
        eq(EV+128+4*user,ch+1)
    def desc(i):
        begin=rd(DM+0x34)
        check(begin%16==0 and rd(DM+0x38)%16==0 and begin!=rd(DM+0x38),"alignment")
        return struct.unpack("<HHIII",cpu.mem_read(begin+i*16,16))
    if n in (3,7,9):
        eq(0x41000047,1,1)
        check(rd(0x41000033,1)>>4==8,"PA07 function I")
    if n==3:
        eq(AC+12,0x1814,2)
        eq(AC+16,0x30502)
        eq(AC+20,0x30502)
        eq(CCL+4,4,1)
        eq(CCL+8,0x55000502)
        eq(CCL+12,0xaa000502)
        eq(CCL,2,1)
    if n==5:
        for i in range(4):
            event(i,14+i,23+i)
            eq(TC+0x400*i+6,0x25,2)
            check(desc(i)==(0xd01,2,TC+0x400*i+32,sym["capture"]+4*i+4,
                            rd(DM+0x34)+16*i),desc(i))
            ctrl,count,src,dst,nxt=desc(4+i)
            check((ctrl,count,rd(src,1),dst,nxt)==(1,1,1,sym["overflow"]+i,0),desc(4+i))
        check(triggers==[pair for i in range(4) for pair in
                         ((i,22+3*i,0),(i+4,21+3*i,2))],triggers)
    if n==6:
        event(0,53,28)
        event(1,68,24)
        eq(TC+28,4095,2)
        eq(TC+0x41c,18431,2)
        eq(ADC+1,2,1)
        eq(ADC+14,2047,2)
        eq(ADC+44,0x502,2)
        check(desc(0)==(0x901,16,ADC+36,sym["ring"]+32,rd(DM+0x34)),desc(0))
        ctrl,count,src,dst,nxt=desc(1)
        check((ctrl,count,rd(src,1),dst,nxt)==(1,1,64,TC+5,0),desc(1))
        check(triggers==[(0,36,2),(1,25,2)],triggers)
    if not live:
        from virtual_lab import run
        run(n,cpu,sym,rd,triggers,rd(DM+0x34))
    if live:
        eq(19*4,sym["EIC_Handler"]|1)
        eq(0xe000e100,8)
        eq(0x40002810,1)
        base=rd(DM+0x34)
        bank=sym["samples"]
        wb=rd(DM+0x38)
        check(desc(0)==(0x501,8,bank+16,DAC+8,base),desc(0))
        def edge(current,left):
            cpu.mem_write(wb,struct.pack("<HHIII",0x501,left,bank+20*current+2*left,DAC+8,base))
            cpu.mem_write(DM+0x4e,bytes([0]))
            cpu.reg_write(UC_ARM_REG_LR,0x1fff1)
            cpu.emu_start(sym["EIC_Handler"]|1,0x1fff0,count=500000)
            eq(0x40002814,1)
            check(cpu.reg_read(UC_ARM_REG_PC)==0x1fff0,"IRQ failed to return")
        for k in range(18):
            current=k%2
            before=cpu.mem_read(bank+20*current,16)
            edge(current,k%9)
            eq(sym["published"],k+1)
            check(desc(0)[2]==bank+20*(1-current)+16,"bad next bank")
            check(cpu.mem_read(bank+20*current,16)==before,"active buffer changed")
            expect=cpu.mem_read(sym["pattern"]+16*(1-current),16)
            check(cpu.mem_read(bank+20*(1-current),16)==expect,"bad bank contents")
            edge(current,k%9)
            eq(sym["refused"],k+1)
            eq(sym["published"],k+1)
        ack=False
        edge(0,4)
        eq(sym["lab_status"],0xe8000001)
        eq(DM,0,2)
        eq(0x41000042,0,1)
        print("PASS 18 live publications, 18 busy refusals and a forced suspend timeout")
    elif n==8:
        check(triggers==[(0,22,2)],triggers)
        a=desc(0)
        b=struct.unpack("<HHIII",cpu.mem_read(a[4],16))
        for j,d in enumerate((a,b)):
            check(d[:4]==(0x501,8,sym["pattern"]+16*(1+j),DAC+8),d)
        check(b[4]==rd(DM+0x34),"bank loop")
    if n in (7,9):
        event(0,14,23)
        eq(CCL+4,4,1)
        eq(CCL,2,1)
        if n==7:
            event(0,14,37)
            event(1,53,38)
            eq(TC+28,7999,2)
        else:
            ctrl,count,src,dst,nxt=desc(0)
            check((ctrl,count,rd(src,1),dst,nxt)==(1,1,0,TC+20,rd(DM+0x34)),desc(0))
            check(triggers==[(0,25,2)],triggers)
            event(1,52,24)
            event(1,52,39)
            event(3,56,40)
            eq(CCL+5,4,1)
            eq(CCL+16,0xaa200302)
            eq(CCL+20,0xaa200302)
            eq(0x41000059,1,1)
            event(2,57,37)
            event(3,56,38)
            eq(TC+27,3,1)
            eq(TC+6,0x122,2)
            eq(TC+0x41c,4999,2)
            eq(TC+0x41e,1999,2)
    print("PASS Thumb main to IDLE WFI",path.name,triggers)


for number in (3,5,6,7,8,9):
    file=Path(sys.argv[1])/f"cm{number}.elf"
    trial(file,number)
    trial(file,number,True)
for stall in (False,True):
    trial(Path(sys.argv[1])/"cm8live.elf",8,stall)
print("PASS 7 forced startup stalls")
