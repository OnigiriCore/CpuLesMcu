"""Run the actual Thumb stage function. MMIO is byte storage with no device side effects."""
import sys
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_WRITE
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC)

with open(sys.argv[1], "rb") as f:
    elf = ELFFile(f)
    start = elf.get_section_by_name(".symtab").get_symbol_by_name("cm_stage")[0]["st_value"]
    blocks = [(s["p_vaddr"],s.data()) for s in elf.iter_segments() if s["p_type"]=="PT_LOAD"]
EV, AC, CCL = 0x42000000, 0x42005000, 0x42005c00
user = EV + 0x80 + 37*4


def trial(lo, hi, even, status, preset=None):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    cpu.mem_map(0, 0x20000)
    cpu.mem_map(0x20000000, 0x4000)
    cpu.mem_map(EV, 0x1000)
    cpu.mem_map(AC, 0x1000)
    for addr, data in blocks:
        cpu.mem_write(addr, data)
    if preset:
        cpu.mem_write(preset[0],bytes([preset[1]]))
    writes = {}

    def record(uc, kind, addr, size, value, context):
        if addr >= EV:
            if addr in writes:
                raise RuntimeError("duplicate write")
            writes[addr]=(size, value & ((1<<(size*8))-1))

    cpu.hook_add(UC_HOOK_MEM_WRITE, record)
    cpu.reg_write(UC_ARM_REG_R0,lo)
    cpu.reg_write(UC_ARM_REG_R1,hi)
    cpu.reg_write(UC_ARM_REG_R2,int(even))
    cpu.reg_write(UC_ARM_REG_SP,0x20004000)
    cpu.reg_write(UC_ARM_REG_LR,0x1fff1)
    cpu.emu_start(start|1,0x1fff0,count=2000)
    if cpu.reg_read(UC_ARM_REG_PC)!=0x1fff0 or cpu.reg_read(UC_ARM_REG_R0)!=status%2**32:
        raise RuntimeError("unexpected return")
    expected = {}
    if status==0:
        expected = {CCL:(1,64), CCL+4:(1,4), AC+2:(2,3)}
        for i in range(2):
            is_set = (i==0)==even
            expected.update({AC+12+i:(1,[lo,hi][i]), AC+16+4*i:(4,0x30540),
                             EV+32+4*i:(4,0x249+i), user+4*i:(4,1 if is_set else 2),
                             CCL+8+4*i:(4,0x200300 | ((0x55 if is_set else 0xaa)<<24))})
    if writes!=expected:
        raise RuntimeError((writes,expected))


for order in (False, True):
    for pair in [(0,1),(20,24),(62,63)]:
        trial(*pair,order,0)
    for pair in [(11,11),(14,13),(0,64)]:
        trial(*pair,order,-1)
    for busy in [(AC,2),(CCL,2),(AC+32,1),(EV+32,1),(EV+36,1),(user,1),(user+4,1)]:
        trial(20,24,order,-2,busy)
print("PASS CM Thumb: 6 routes, 6 invalid bands, 14 busy cases")
