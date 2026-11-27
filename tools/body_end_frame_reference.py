#!/usr/bin/env python3
"""Compare original body-end drag/sleep routines without replacing arithmetic.

Virtual body transforms and force routing execute their original functions.
Sleep's external owner predicates are explicit getter-boundary inputs. Original
PPC, banks and debug metadata remain private and are not part of the runtime.
"""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_rigid_body_reference import State
from vehicle_ppc_reference import DOL_SHA256
import hashlib

class Spec(C.Structure):
    _fields_=[('physical_key',C.c_uint32),('spec_key',C.c_uint32)]+[(n,C.c_float*4) for n in ['collision_box_pad','drag','world_moment_scale','object_moment_scale','ground_elasticity','object_elasticity','angular_drag','wall_elasticity','ground_moment_scale','local_cg']]+[(n,C.c_float*2) for n in ['object_friction','wall_friction','ground_friction']]+[(n,C.c_float) for n in ['gravity','natural_angular_damping','sleep_velocity']]+[(n,C.c_uint32) for n in ['base_material_key','default_collision_box_key']]+[(n,C.c_bool) for n in ['no_ground_collisions','immobile_object_collisions','no_world_collisions','instance_collisions_3d','no_object_collisions']]
class Sleep(C.Structure):
    _fields_=[('animating',C.c_bool),('had_object_collision',C.c_bool),('suspension_present',C.c_bool),('suspension_contact_count',C.c_uint),('body_contact_count',C.c_uint),('dead_on_wheels',C.c_float)]
class Original(OriginalContactReference):
    OWNER=0x60001000;CELL=0x60002000;STATE=0x60003000;SPEC=0x60004000
    VT=0x60005000;VEHICLE=0x60006000;SUSPENSION=0x60007000;IVT=0x60008000;VVT=0x60009000;SVT=0x6000a000
    ANIM=0x6000f100;CONTACT=0x6000f104;GROUND=0x6000f108
    def __init__(self,raw,sqrt):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Wrong source executable')
        self.predicates={};super().__init__(raw,sqrt)
        self.extra_allowed=((0x80234b28,0x80235170),(0x80234320,0x802343dc),(0x80238e1c,0x80238eb8),(0x8023c278,0x8023c33c),(0x8023bd64,0x8023bdc4),(0x80266e84,0x80266e98),(0x801930e8,0x8019310c),(0x801931c0,0x8019321c),(0x801933d8,0x80193458),(0x801935a4,0x801935e8))
    def _hook(self,u,pc,size,data):
        if pc in self.predicates:
            u.reg_write(self.reg.UC_PPC_REG_3,self.predicates[pc]);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
        super()._hook(u,pc,size,data)
    def setup(self,s,spec,dim,radius,contact,vehicle):
        u=self.u;r=self.reg;self.pair1={};self.instructions=0
        owner=bytearray(0x200);state=bytearray(0xb0);layout=bytearray(0x120);vt=bytearray(0x168);ivt=bytearray(0x168)
        struct.pack_into('>I',owner,0x88,self.CELL);struct.pack_into('>I',owner,0x94,self.SPEC);struct.pack_into('>I',owner,0x50,self.VT);struct.pack_into('>I',owner,0x5c,self.IVT)
        struct.pack_into('>3f',owner,0xf0,*dim);struct.pack_into('>3f',owner,0x100,*s.local_cg)
        struct.pack_into('>16f',owner,0xa0,*s.world_inverse_inertia)
        for n,at in [('quaternion',0),('position',0x10),('velocity',0x20),('angular_velocity',0x30),('inertia',0x40),('force',0x50),('torque',0x60),('orientation',0x70)]:
            v=getattr(s,n);struct.pack_into('>'+str(len(v))+'f',state,at,*v)
        struct.pack_into('>f',state,0x3c,s.inverse_mass);struct.pack_into('>H',state,0x1c,s.flags);state[0x5c]=contact;state[0x5d]=s.status;struct.pack_into('>f',state,0x6c,radius)
        struct.pack_into('>3f',layout,0x10,*spec.drag[:3]);struct.pack_into('>3f',layout,0x60,*spec.angular_drag[:3]);struct.pack_into('>f',layout,0xf8,spec.sleep_velocity)
        for off,fn in [(0x150,0x80234f0c),(0x148,0x80234ea4),(0x120,0x802350a8),(0x118,0x8023510c)]:struct.pack_into('>h',vt,off,-0x4c);struct.pack_into('>I',vt,off+4,fn)
        for off,fn in [(0x100,0x8023bd64 if vehicle else 0x80266e84),(0x98,self.CONTACT)]:struct.pack_into('>h',ivt,off,-0x58);struct.pack_into('>I',ivt,off+4,fn)
        u.mem_write(self.OWNER,bytes(owner));u.mem_write(self.CELL,struct.pack('>I',self.STATE));u.mem_write(self.STATE,bytes(state));u.mem_write(self.SPEC,bytes(layout));u.mem_write(self.VT,bytes(vt));u.mem_write(self.IVT,bytes(ivt));u.mem_write(0x7000f000,bytes(4096))
        u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_3,self.OWNER);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
    def run(self,entry):
        self.u.emu_start(entry,0x6000fff0,count=80000,timeout=1000000)
        if self.u.reg_read(self.reg.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original body end exceeded budget')
    def drag(self,s,spec,dim):
        self.setup(s,spec,dim,1,0,False);self.predicates={};self.run(0x80234b28)
        out=State.from_buffer_copy(bytes(s));b=bytes(self.u.mem_read(self.STATE,0xb0));out.force[:]=struct.unpack_from('>3f',b,0x50);out.torque[:]=struct.unpack_from('>3f',b,0x60);out.flags=struct.unpack_from('>H',b,0x1c)[0];out.status=b[0x5d];return out
    def sleep(self,s,spec,radius,inputs=None,points=0):
        self.setup(s,spec,(1,1,1),radius,inputs.body_contact_count if inputs else points,inputs is not None)
        self.predicates={}
        if inputs:
            self.predicates={self.ANIM:int(inputs.animating),self.CONTACT:int(inputs.had_object_collision),self.GROUND:inputs.suspension_contact_count}
            self.u.mem_write(self.OWNER+0x148,struct.pack('>I',self.VEHICLE));self.u.mem_write(self.OWNER+0x14c,struct.pack('>I',self.SUSPENSION if inputs.suspension_present else 0));self.u.mem_write(self.OWNER+0x164,struct.pack('>f',inputs.dead_on_wheels))
            v=bytearray(0x188);struct.pack_into('>I',v,0x184,self.ANIM);self.u.mem_write(self.VEHICLE,struct.pack('>II',0,self.VVT));self.u.mem_write(self.VVT,bytes(v))
            v=bytearray(0xa8);struct.pack_into('>I',v,0xa4,self.GROUND);self.u.mem_write(self.SUSPENSION,struct.pack('>II',0,self.SVT));self.u.mem_write(self.SVT,bytes(v))
        self.run(0x8023c278 if inputs else 0x80238e1c);return bool(self.u.reg_read(self.reg.UC_PPC_REG_3))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin-reference',type=Path,required=True);p.add_argument('--cases',type=int,default=1024);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
    estimate=DolphinFrsqrteReference(a.dolphin_reference);o=Original(a.dol.read_bytes(),estimate)
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-body-end-') as t:
        lib=Path(t)/'end.so';subprocess.run(['cc','-shared','-fPIC','-O1','-std=c11','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-I'+str(root/'include'),*[str(root/'source_bmw'/n) for n in ['mw_body_end_frame.c','mw_original_rigid_body.c','mw_gekko_math.c']],'-lm','-o',str(lib)],check=True);c=C.CDLL(str(lib))
        c.mw_body_end_drag.argtypes=[C.POINTER(State),C.POINTER(Spec),C.POINTER(C.c_float),C.POINTER(C.c_bool)];c.mw_body_end_drag.restype=C.c_bool
        c.mw_body_should_sleep.argtypes=[C.POINTER(State),C.c_float,C.c_float,C.c_uint,C.POINTER(C.c_bool)];c.mw_body_should_sleep.restype=C.c_bool
        c.mw_vehicle_body_should_sleep.argtypes=[C.POINTER(State),C.c_float,C.c_float,C.POINTER(Sleep),C.POINTER(C.c_bool)];c.mw_vehicle_body_should_sleep.restype=C.c_bool
        rng=random.Random(0x80234b28);errors=[];counts={'drag':0,'base_sleep':0,'vehicle_sleep':0}
        for i in range(a.cases):
            s=State();s.inverse_mass=1/1500;s.inertia[:]=(500,1000,800);s.orientation[:]=(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1);s.quaternion[3]=1
            # Exact orthonormal axis permutations/signs also test nonidentity transforms.
            if i&1:
                q=[rng.uniform(-1,1) for _ in range(4)];norm=math.sqrt(sum(x*x for x in q));x,y,z,w=[v/norm for v in q]
                s.orientation[:]=(1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),0,2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),0,2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y),0,0,0,0,1)
            s.velocity[:]=[rng.uniform(-80,80) for _ in range(3)];s.angular_velocity[:]=[rng.uniform(-8,8) for _ in range(3)];s.force[:]=[rng.uniform(-100,100) for _ in range(3)];s.torque[:]=[rng.uniform(-100,100) for _ in range(3)];s.flags=[0,2,0x20,0x800,0x820,0x822][i%6];s.status=i%3
            spec=Spec();spec.drag[:]=(rng.random(),rng.random(),rng.random(),0);spec.angular_drag[:]=(rng.random(),rng.random(),rng.random(),0);spec.sleep_velocity=rng.uniform(0,120)
            dim=(C.c_float*3)(*[rng.uniform(.05,5) for _ in range(3)])
            expected=o.drag(s,spec,dim);actual=State.from_buffer_copy(bytes(s));wake=C.c_bool()
            assert c.mw_body_end_drag(C.byref(actual),C.byref(spec),dim,C.byref(wake));counts['drag']+=1
            if bytes(expected)!=bytes(actual):errors.append({'case':i,'part':'drag','expected_force':list(expected.force),'actual_force':list(actual.force),'expected_torque':list(expected.torque),'actual_torque':list(actual.torque)})
            if i%7==0:s.velocity[:]=(0,0,0);s.angular_velocity[:]=(0,0,0);spec.sleep_velocity=0
            elif i%11==0:s.velocity[:]=(1,0,0);s.angular_velocity[:]=(0,0,0);spec.sleep_velocity=1
            radius=C.c_float(rng.uniform(0,5)).value;points=i%9;result=C.c_bool();expected=o.sleep(s,spec,radius,points=points)
            assert c.mw_body_should_sleep(C.byref(s),radius,spec.sleep_velocity,points,C.byref(result));counts['base_sleep']+=1
            if expected!=result.value:errors.append({'case':i,'part':'base_sleep'})
            inp=Sleep(bool(i&1),bool(i&2),bool(i&4),(i//8)%5,(i//40)%7,[0.,1.99,2.,2.01,10.][i%5]);expected=o.sleep(s,spec,radius,inputs=inp)
            assert c.mw_vehicle_body_should_sleep(C.byref(s),radius,spec.sleep_velocity,C.byref(inp),C.byref(result));counts['vehicle_sleep']+=1
            if expected!=result.value:errors.append({'case':i,'part':'vehicle_sleep'})
        result={'source_sha256':DOL_SHA256,'counts':counts,'errors':errors[:30],'error_count':len(errors),'limits':['Sleep owner animation/object-contact/suspension getters are explicit supplied boundary values','Original drag numeric/virtual transform and force methods execute unchanged','Original Gekko ABI/PS/sqrt model does not establish complete hardware FPSCR/subnormal parity']};a.output.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k not in ['errors','limits']}));assert not errors
if __name__=='__main__':main()
