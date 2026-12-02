#!/usr/bin/env python3
"""Offline original suspension-count/getter/camera-dispatch verification.

No uploaded executable bytes are bundled. These bounded stages prove the
normal SuspensionRacer count provider, not an entire camera frame schedule.
"""
import argparse
import ctypes
import json
import struct
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference

class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x8024ab50,0x8024ab90),(0x8024ae68,0x8024ae6c),
                            (0x8024b160,0x8024b168),(0x80268ecc,0x80268ed4),
                            (0x8006d174,0x8006d1a0))
        self.stop_contact=False
    def _hook(self,u,pc,size,user):
        if self.stop_contact and pc in (0x8024ab90,0x8024ae68):
            u.emu_stop();return
        return super()._hook(u,pc,size,user)
    def reset_registers(self):
        self.instructions=0;self.pair1={}
        self.u.reg_write(self.reg.UC_PPC_REG_1,0x7000f000)
    def increment(self,count,compression,normal):
        self.reset_registers();u=self.u;r=self.reg
        u.mem_write(0x7000f160,struct.pack('>I',count))
        self.putfloating(29,compression);self.putfloating(11,normal)
        self.stop_contact=True
        u.emu_start(0x8024ab50,0x6000fff0,count=64)
        self.stop_contact=False
        return struct.unpack('>I',u.mem_read(0x7000f160,4))[0]
    def publish_and_camera(self,count):
        self.reset_registers();u=self.u;r=self.reg
        owner,table,action,anchor=0x60001000,0x60002000,0x60003000,0x60004000
        u.mem_write(owner,bytes(0x200));u.mem_write(table,bytes(0x200))
        u.mem_write(action,bytes(0x100));u.mem_write(anchor,bytes(0x100))
        u.mem_write(owner+4,struct.pack('>I',table))
        u.mem_write(table+0xa0,struct.pack('>h2xI',0,0x80268ecc))
        u.mem_write(action+0x34,struct.pack('>I',anchor))
        u.mem_write(0x7000f160,struct.pack('>I',count))
        u.reg_write(r.UC_PPC_REG_26,owner)
        u.emu_start(0x8024b160,0x8024b168,count=8)
        u.reg_write(r.UC_PPC_REG_3,owner);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x80268ecc,0x6000fff0,count=8)
        got=u.reg_read(r.UC_PPC_REG_3)
        u.reg_write(r.UC_PPC_REG_29,owner);u.reg_write(r.UC_PPC_REG_31,action)
        u.emu_start(0x8006d174,0x8006d1a0,count=32)
        grounded=struct.unpack('>I',u.mem_read(anchor+0xc4,4))[0]
        return got,grounded

def verify(path):
    ref=Reference(path.read_bytes());cases=0
    normals=[-1,0,.19999998807907104,ctypes.c_float(.2).value,.20000001788139343,.5,1]
    for compression in (-1,0,1e-8,.1):
        for normal in normals:
            for count in range(4):
                expected=count+int(compression>0 and normal>ctypes.c_float(.2).value)
                actual=ref.increment(count,compression,normal)
                assert actual==expected,(compression,normal,count,actual,expected)
                getter,grounded=ref.publish_and_camera(actual)
                assert getter==expected and grounded==int(expected>0)
                cases+=1
    for mask in range(16):
        count=0
        for wheel in range(4):count=ref.increment(count,.1 if mask&(1<<wheel) else 0,1)
        assert count==mask.bit_count()
        assert ref.publish_and_camera(count)==(count,int(bool(count)))
        cases+=1
    return dict(cases=cases,mismatches=0,
                source_stages=['8024AB50..8024AB90','8024B160..8024B168',
                               '80268ECC..80268ED4','8006D174..8006D1A0'],
                limits=['Explicit source compression/normal inputs; their earlier producers are separate',
                        'Zeroed anchor at bounded dispatch entry; whole frame clearing/timing not claimed',
                        'Normal SuspensionRacer only; other suspension subclasses not claimed'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();report=verify(a.dol);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
