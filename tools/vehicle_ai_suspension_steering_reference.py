#!/usr/bin/env python3
"""Full unchanged original DoAISteering, including stored maximum degrees."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_race_ai_reference import Reference as Base,ROOT,real
from vehicle_ppc_reference import DOL_SHA256
class Reference(Base):
 def __init__(self,raw):super().__init__(raw);self.extra_allowed+=((0x80248a34,0x80248a78),(0x80043110,0x8004313c))
 def shortcut(self,base,glue):
  self.u.mem_write(0x600017c8,real(base));self.u.mem_write(0x600017d8,real(glue));self.run(0x80043110);return real(self.floating(1))
 def steering(self,style,tires,raw):
  owner=bytearray(1024);struct.pack_into('>I',owner,0xa8,0x60003000);self.u.mem_write(0x60001000,bytes(owner));self.u.mem_write(0x60003048,real(tires));state=bytearray(256);struct.pack_into('>f',state,0x8c,raw);struct.pack_into('>h',state,0xc8,style);self.u.mem_write(0x60002000,bytes(state));self.u.reg_write(self.reg.UC_PPC_REG_4,0x60002000);self.run(0x80248a34);return bytes(self.u.mem_read(0x60001130,4)),real(self.floating(1))
def verify(dol,output,cases):
 rng=random.Random(0x248a34);ref=Reference(dol.read_bytes())
 with tempfile.TemporaryDirectory(prefix='mw-ai-suspension-') as tmp:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True);lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_suspension_steering;fn.argtypes=[C.c_uint32,C.c_float,C.c_float,C.POINTER(C.c_float),C.POINTER(C.c_float)];fn.restype=C.c_bool;skill=lib.mw_original_race_ai_shortcut_skill;skill.argtypes=[C.c_float,C.c_float,C.POINTER(C.c_float)];skill.restype=C.c_bool
  for i in range(cases):
   style=i%3;tires=C.c_float(rng.uniform(.1,2)).value;raw=C.c_float(rng.uniform(-1,1)).value;m=C.c_float();t=C.c_float();assert fn(style,tires,raw,C.byref(m),C.byref(t));expected=ref.steering(style,tires,raw);assert expected==(real(m.value),real(t.value)),(i,expected,m.value,t.value)
   base=C.c_float(rng.uniform(-1,2)).value;glue=C.c_float(rng.uniform(-.5,.5)).value;value=C.c_float();assert skill(base,glue,C.byref(value));assert real(value.value)==ref.shortcut(base,glue)
 report={'source_dol_sha256':DOL_SHA256,'complete_original_DoAISteering_calls':cases,'complete_original_GetShortcutSkill_calls':cases,'float_bit_or_state_mismatches':0,'limitations':['Selection requires actual IHumanAI presence/IsPlayerSteering result; no driver-class heuristic','Actual fBaseSkill and fGlueOutput remain required owner state','Does not establish full navigation or trajectory equivalence']};output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
