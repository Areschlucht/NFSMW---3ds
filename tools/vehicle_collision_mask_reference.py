#!/usr/bin/env python3
"""Check original LoadBehaviors driver-class collision-mask producer spans."""
import argparse,ctypes as C,json,random,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
ROOT=Path(__file__).resolve().parents[1]
class Ref(OriginalContactReference):
 def __init__(self,raw):super().__init__(raw,None);self.extra_allowed=((0x80212e84,0x80212e88),(0x80212ee4,0x80212f18))
 def mask(self,driver):
  u=self.u;r=self.reg;self.instructions=0;self.pair1={};u.reg_write(r.UC_PPC_REG_5,driver);u.reg_write(r.UC_PPC_REG_16,0)
  # Execute the source compare, then its unchanged branch span; the omitted
  # intervening numeric extent loads do not write CR0, r5 or r16.
  u.emu_start(0x80212e84,0x80212e88,count=1);u.emu_start(0x80212ee4,0x80212f18,count=40)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x80212f18:raise ValueError('Original mask branch budget')
  return u.reg_read(r.UC_PPC_REG_16)
def main():
 p=argparse.ArgumentParser();p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 with tempfile.TemporaryDirectory()as t:
  so=Path(t)/'mask.so';files=['mw_body_world','mw_vehicle_world','mw_vehicle_world_intersection','mw_body_collision_shapes','mw_body_collision_response','mw_body_collision','mw_gekko_math'];subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{x}.c'for x in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_world_collision_mask.argtypes=[C.c_uint32];lib.mw_body_world_collision_mask.restype=C.c_uint32;ref=Ref(a.dol.read_bytes());rng=random.Random(0x212ee4);cases=[*range(16),0xffffffff,0x80000000,0x7fffffff,*[rng.getrandbits(32)for _ in range(1024)]];errors=[]
  for driver in cases:
   expected=ref.mask(driver);got=lib.mw_body_world_collision_mask(driver)
   if got!=expected:errors.append([driver,got,expected])
  report=dict(cases=len(cases),mismatches=len(errors),first=errors[:2],source='LoadBehaviors driver_class+148 -> r16 -> RBComplexParams+34 at80212FE0; source DriverClass enum HUMAN0 TRAFFIC1 COP2 RACER3 NONE4 NIS5 REMOTE6',scope='Unchanged source compare/branch spans, unrelated intervening extent conversion excluded; no behavior interface construction claim.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
