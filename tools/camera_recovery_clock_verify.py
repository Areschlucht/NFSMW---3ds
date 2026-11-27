#!/usr/bin/env python3
"""Verify the actual Sim-time to WorldTimer producer used by chase timers."""
import argparse,ctypes,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from camera_recovery_verify import Reference,DOL_SHA
class ClockReference(Reference):
    INSTANCE=0x80420000
    def clock(self,time):
        from unicorn import ppc_const as r
        u=self.uc;u.mem_write(0x8049896c,struct.pack('>f',time));u.reg_write(r.UC_PPC_REG_30,0x43300000)
        u.reg_write(r.UC_PPC_REG_FPR0+30,0);u.reg_write(r.UC_PPC_REG_FPR0+31,struct.unpack('>Q',self.dol.read(0x803f6328,8))[0])
        self.allowed=((0x8020a128,0x8020a198),(0x802782fc,0x80278308));self.extra_write_ranges=((0x8041ed20,0x8041ed40),(0x804800c0,0x804800c4))
        self.run(0x8020a128,0x8020a198);return struct.unpack('>I',bytes(u.mem_read(0x804800c0,4)))[0]
def verify(dol):
    root=Path(__file__).resolve().parents[1];ref=ClockReference(dol.read_bytes());rng=random.Random(0x8020a128)
    inputs=[0,1/60,1/30,1,1.5,60,3600,86400,500000]
    for i in range(200):
        time=ctypes.c_float(i/60).value;inputs.extend([time,ctypes.c_float(time+.000125).value])
    inputs.extend(rng.uniform(0,500000) for _ in range(600))
    with tempfile.TemporaryDirectory(prefix='camera-clock-') as td:
        so=Path(td)/'clock.so';sources=['mw_drive_camera','mw_original_camera_direction','mw_original_camera_cubic','mw_gekko_math']
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(root/'include'),*[str(root/'source_bmw'/(s+'.c')) for s in sources],'-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));fn=lib.mw_drive_camera_world_timer;fn.argtypes=[ctypes.c_float,ctypes.POINTER(ctypes.c_uint32)];fn.restype=ctypes.c_bool
        for time in inputs:
            time=ctypes.c_float(time).value;actual=ctypes.c_uint32();assert fn(time,ctypes.byref(actual));expected=ref.clock(time)
            if actual.value!=expected:raise AssertionError((time,actual.value,expected))
        for invalid in (-1,math.nan,math.inf,536871):
            actual=ctypes.c_uint32(0x12345678);assert not fn(invalid,ctypes.byref(actual));assert actual.value==0x12345678
    return dict(dol_sha256=DOL_SHA,world_timer_exact_cases=len(inputs),original_windows=['8020A128..8020A194','802782FC..80278304'],instructions_patched=0,producer='WorldTimer=trunc(fmadds(last committed float Sim time,4000,.5))',limits=['Positive source times whose rounded ticks fit original signed int32 conversion','WorldTimer update scheduling remains the caller\'s responsibility'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=verify(a.dol);a.output.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
