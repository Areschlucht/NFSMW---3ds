#!/usr/bin/env python3
"""Compare native FE eye/target/up with unpatched USA GameCube construction.

Original inputs and Dolphin's pinned estimate sources remain private. The
bounded reference stops at eCreateLookAtMatrix's entry to capture its actual
three vector arguments; it does not replace the bank or rotation producers.
"""
import argparse
import ctypes
import hashlib
import json
import random
from pathlib import Path
import struct
import subprocess
import tempfile

from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from unicorn import ppc_const as r

DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'

class PoseReference(OriginalContactReference):
    def __init__(self,raw,oracle):
        super().__init__(raw,oracle)
        self.extra_allowed=((0x800787ac,0x8007891c),(0x80066708,0x800667b8),
            (0x80060ac0,0x80060b8c),(0x8005ce20,0x8005cf50),
            (0x8010ab28,0x8010b704),(0x80329e28,0x80329fa4))
        self.u.reg_write(r.UC_PPC_REG_13,0x80506dc0)
        self.u.reg_write(r.UC_PPC_REG_2,0x80516dc0)

    def pose(self,values):
        u=self.u;u.mem_write(0x60001000,struct.pack('>8f',*values))
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60000000),
                          (r.UC_PPC_REG_4,0x60001000),(r.UC_PPC_REG_LR,0x6000fff0)):
            u.reg_write(reg,value)
        u.emu_start(0x800787ac,0x8010af38,count=50000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x8010af38:raise ValueError('FE pose reference budget')
        return b''.join(bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_0+i),12)) for i in (4,5,6))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--dolphin-reference',type=Path,required=True)
    p.add_argument('--source-report',type=Path,required=True)
    p.add_argument('--output',type=Path)
    p.add_argument('--random-cases',type=int,default=2048)
    a=p.parse_args()
    raw=a.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA:raise ValueError('Unexpected original DOL')
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-fe-pose-') as tmp,DolphinFrsqrteReference(a.dolphin_reference) as oracle:
        so=Path(tmp)/'native.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
            '-fno-fast-math','-shared','-fPIC','-I'+str(root/'include'),
            *[str(root/'source_bmw'/name) for name in ('mw_frontend_camera_pose.c','mw_original_camera_placement.c','mw_gekko_math.c')],
            '-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));vec=ctypes.c_float*3;data=ctypes.c_float*8
        lib.mw_frontend_camera_pose.argtypes=[data,vec,vec,vec];lib.mw_frontend_camera_pose.restype=ctypes.c_bool
        fields=('cam_orbit_vertical','cam_orbit_horizontal','cam_orbit_radius','cam_roll_angle',
                'cam_fov','cam_lookat_x','cam_lookat_y','cam_lookat_z')
        report=json.loads(a.source_report.read_text())
        if report['source_sha256']['dol']!=DOL_SHA:raise ValueError('Unexpected static report')
        cases=[(name,[c['fields'][f]['value'] for f in fields]) for name,c in sorted(report['cameras'].items())]
        rng=random.Random(20051212)
        for i in range(a.random_cases):
            cases.append(('random-'+str(i),[rng.uniform(-720,720),rng.uniform(-720,720),rng.uniform(.5,40),
                rng.uniform(-720,720),rng.uniform(30,100),*[rng.uniform(-5,5) for _ in range(3)]]))
        for angle in (-720,-360,-180,-90,0,90,180,360,720):
            for other in (0,90,180,360):cases.append(('axis',[angle,other,7,0,55,0,0,0]))
        ref=PoseReference(raw,oracle)
        for name,values in cases:
            values=list(data(*values));expected=ref.pose(values);eye,target,up=vec(),vec(),vec()
            if not lib.mw_frontend_camera_pose(data(*values),eye,target,up):raise AssertionError(('native rejection',name,values))
            actual=struct.pack('>9f',*eye,*target,*up)
            if actual!=expected:
                raise AssertionError((name,values,struct.unpack('>9f',actual),struct.unpack('>9f',expected)))
        # Invalid input cannot partially publish a pose or leak non-finite math.
        bad=[float('nan'),float('inf'),-float('inf')]
        rejected=0
        for at in range(8):
            for value in bad:
                values=[97,-3,5.5,7,55,1,-.3,.3];values[at]=value
                outputs=[vec(11,12,13) for _ in range(3)];before=[bytes(v) for v in outputs]
                assert not lib.mw_frontend_camera_pose(data(*values),*outputs)
                assert [bytes(v) for v in outputs]==before;rejected+=1
        result={'schema':1,'original_dol_sha256':DOL_SHA,'authored_cases':18,
                'numeric_cases':len(cases),'bit_mismatches':0,'nonfinite_rejections':rejected,
                'boundary':'Unpatched CreateCameraMatrix through its actual eye/target/up arguments; excludes final look-at matrix, menu state selection, GPU and hardware'}
        if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result))

if __name__=='__main__':main()
