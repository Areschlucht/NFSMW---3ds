#!/usr/bin/env python3
"""Complete original OnReverse owner-state/gear-command comparisons."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_race_ai_steer_reference import Reference,Input as SteeringInput,State
from vehicle_race_ai_reference import Output,ROOT,real
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Input(C.Structure):_fields_=[(n,C.c_float*3) for n in ('position','destination','forward')]+[('current_speed',C.c_float),('drive_flags',C.c_uint32)]+[(n,C.c_bool) for n in ('reverse_override','transmission_present','is_reversing')]
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x1dee0);coverage={'forward_shift':0,'reverse_shift':0,'reversing_speed_true':0,'reversing_speed_false':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-reverse-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_reverse;fn.argtypes=[C.POINTER(C.c_bool),C.POINTER(Input),C.POINTER(Output)];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   x=Input();x.position[:]=[rng.uniform(-1000,1000) for _ in range(3)];angle=rng.uniform(-math.pi,math.pi);x.forward[:]=[math.sin(angle),0,math.cos(angle)];x.destination[:]=[v+rng.uniform(-50,50) for v in x.position];x.current_speed=rng.choice([0,14.999999,15,15.000001,30]);x.drive_flags=i%8;x.reverse_override=i%17==0;x.transmission_present=i%11!=0;x.is_reversing=i%3==0;before=bool(i%2)
   s=SteeringInput()
   for n in ('position','destination','forward'):getattr(s,n)[:]=getattr(x,n)
   for n in ('current_speed','drive_flags','reverse_override','transmission_present','is_reversing'):setattr(s,n,getattr(x,n))
   commands,_,_=ref.steer(State(),s,entry=0x8001dee0,reversing_speed=before);expected=bool(struct.unpack('>I',bytes(ref.u.mem_read(0x600010ac,4)))[0]);state=C.c_bool(before);o=Output();assert fn(C.byref(state),C.byref(x),C.byref(o));actual=[(c.kind,c.gear,real(c.value)) for c in o.commands[:o.count]]
   if commands!=actual or state.value!=expected:raise AssertionError((i,commands,actual,expected,state.value))
   coverage['reversing_speed_true' if state.value else 'reversing_speed_false']+=1
   for _,gear,_ in commands:coverage['forward_shift' if gear==2 else 'reverse_shift']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_reverse_calls':cases,'owner_state_or_command_mismatches':0,'coverage':coverage,'limitations':['Original physical/interface getters explicit; sourcegearcommands capturedbeforephysicaltransmissionconsumption','Not a complete desired-path or reverse-override-timer producer']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
