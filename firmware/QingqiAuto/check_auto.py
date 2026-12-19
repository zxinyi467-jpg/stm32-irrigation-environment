from unicorn import *
from unicorn.arm_const import *
from pathlib import Path
import struct,re,json
for variant in ['QingqiAuto']:
    path=Path(__file__).parent/'Objects'/variant
    sym={k:int(v,16) for k,v in re.findall(r'^\s*(\w+)\s+(0x\w+)\s+(?:Thumb Code|Data)',(path.parent.parent/'Listings'/'QingqiAuto.map').read_text(errors='ignore'),re.M)}
    u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    for a in [0x8000000,0x20000000,0x40000000,0x40010000,0x1fff0000]:u.mem_map(a,65536)
    blob=path.with_suffix('.bin').read_bytes()
    u.mem_write(0x8000000,blob)
    sp,pc=struct.unpack_from('<II',blob)
    u.reg_write(UC_ARM_REG_SP,sp)
    u.emu_start(pc,sym['main']-1,count=20000)
    assert u.reg_read(UC_ARM_REG_PC)==sym['main']-1
    def get(k):return int.from_bytes(u.mem_read(sym[k],4),'little')
    def setv(k,v):u.mem_write(sym[k],struct.pack('<I',v&0xffffffff))
    def call(k,x=0):
        u.reg_write(UC_ARM_REG_R0,x)
        u.reg_write(UC_ARM_REG_LR,0x800f001)
        u.emu_start(sym[k],0x800f000,count=100000)
        assert u.reg_read(UC_ARM_REG_PC)==0x800f000,k
    def check(raw,on):
        call('control',raw)
        assert get('pump_on')==on,(raw,get('pump_on'))
        assert int.from_bytes(u.mem_read(0x40010c10,4),'little')==(1 if on else 65536)
    assert get('armed')==0 and get('mqtt_ok')==0
    for raw,on in [(1651,0),(3017,0),(3018,1),(2800,1),(2726,1),(2725,0),(3604,1),(3905,0),(3604,1),(1350,0),(4096,0)]:
        check(raw,on)
    check(3604,1)
    setv('ms',59900)
    check(3604,0)
    assert get('mode')==3
    setv('ms',72000)
    check(3604,0)
    check(0,0)
    assert get('mode')==3
    check(1651,0)
    assert get('mode')==0
    check(3604,1)
    setv('run_ms',59999)
    call('SysTick_Handler')
    assert get('cutoff')==1 and int.from_bytes(u.mem_read(0x40010c10,4),'little')==65536
    check(3604,0)
    print('PASS: offline PB0, hysteresis 3018/2725, invalid, timeout lock, wet recovery, SysTick 60000')
