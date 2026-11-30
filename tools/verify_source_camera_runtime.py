#!/usr/bin/env python3
"""Compare recurring live chase frames against original ordinary stage windows.

The admission frame seeds explicit state; constructor transitions and original
query producers are not included in this numerical composition comparison.
"""
import argparse,ctypes,hashlib,json,math,struct,subprocess,tempfile
from pathlib import Path
from drive_camera_reference import DriveReference,Camera,Anchor,Cache,Tuning,DesiredInput,anchor_be,packed,r
from camera_recovery_tuning_verify import TuningReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from verify_source_chase import Asset,Config
from camera_recovery_cubic_verify import Cubic

class Providers(ctypes.Structure):
    _fields_=[('timer',ctypes.c_uint32),('top',ctypes.c_float),('damping',ctypes.c_float),('drift',ctypes.c_float),('scale',ctypes.c_float),*[(n,ctypes.c_bool) for n in ('ground','under','nos','changing','rear')],('dutch',ctypes.c_float*3)]
def channels(state):
    return b''.join(packed(c) for items in ([state.fov],state.eye,state.look,state.forward,state.up) for c in items)
def set_channels(state,raw):
    at=0
    for name in ('fov','eye','look','forward','up'):
        for index in range(1 if name=='fov' else 3):
            v=struct.unpack_from('>10f2h',raw,at);c=Cubic(*v[:4],(ctypes.c_float*4)(*v[4:8]),*v[8:]);at+=44
            if name=='fov':state.fov=c
            else:getattr(state,name)[index]=c
def verify(args):
    root=Path(__file__).resolve().parents[1];raw=args.dol.read_bytes();oracle=DolphinFrsqrteReference(args.dolphin);reference=DriveReference(raw,oracle,args.elf);tune=TuningReference(raw)
    arr=ctypes.c_float*3;mat=ctypes.c_float*16;count=0
    shim='''#include "chase_camera.h"
#include <stdlib.h>
#include <string.h>
void *test_new(const void *data,size_t bytes,unsigned mode){MwChaseAsset a;ChaseCamera*c=calloc(1,sizeof(*c));DriveState car={0};if(!c||!mw_chase_asset_open(&a,data,bytes)||!chase_reset(c,&car,0)||!chase_bind_source(c,&a,0x4e085fb3,mode,0)){free(c);return 0;}return c;}
void test_free(void*p){free(p);}
void test_state(void*p,MwDriveCamera*c,MwDriveCameraAnchor*a,MwChaseSourceConfig*s,float*out){ChaseCamera*v=p;*c=v->source_driver;*a=v->source_anchor;*s=v->source;memcpy(out,v->eye,12);memcpy(out+3,v->target,12);memcpy(out+6,v->up,12);memcpy(out+9,v->source_view,64);out[25]=v->fov;}
'''
    with tempfile.TemporaryDirectory(prefix='source-camera-runtime-') as td:
        path=Path(td);(path/'shim.c').write_text(shim);so=path/'runtime.so'
        sources=['chase_camera','mw_chase_source','mw_drive_camera','mw_original_camera_direction','mw_original_camera_tuning','mw_original_camera_cubic','mw_original_camera_profile','mw_gekko_math']
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(root/'include'),str(path/'shim.c'),*[str(root/'source_bmw'/(s+'.c')) for s in sources],'-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));lib.test_new.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_uint];lib.test_new.restype=ctypes.c_void_p;lib.test_free.argtypes=[ctypes.c_void_p]
        lib.test_state.argtypes=[ctypes.c_void_p,ctypes.POINTER(Camera),ctypes.POINTER(Anchor),ctypes.POINTER(Config),ctypes.POINTER(ctypes.c_float)]
        step=lib.chase_step_source_body_live;step.argtypes=[ctypes.c_void_p,mat,arr,arr,ctypes.c_float,ctypes.POINTER(Providers)];step.restype=ctypes.c_bool
        data=ctypes.create_string_buffer(args.asset.read_bytes());origin=arr(2950,0,980)
        for mode in (2,3,5):
            camera=lib.test_new(data,len(args.asset.read_bytes()),mode);assert camera
            state=Camera();anchor=Anchor();config=Config();output=(ctypes.c_float*26)();p=Providers(40000,75,0,0,1,True,False,False,False,False,arr())
            b=mat(1,0,0,0,0,1,0,0,0,0,1,0,1000,5,3000,1);assert step(camera,b,arr(),origin,1/60,ctypes.byref(p));lib.test_state(camera,ctypes.byref(state),ctypes.byref(anchor),ctypes.byref(config),output)
            for frame in range(64):
                yaw=frame*.031;pitch=math.sin(frame*.1)*.12;cy,sy,cp,sp=math.cos(yaw),math.sin(yaw),math.cos(pitch),math.sin(pitch)
                b=mat(cy,0,-sy,0,sy*sp,cp,cy*sp,0,sy*cp,-sp,cy*cp,0,1000+frame*.14,5+math.sin(frame*.12),3000+frame*.4,1)
                speed=(0,8,10,13,25,40,71,18)[frame%8];sign=-1 if 24<=frame<40 else 1;v=arr(*[sign*speed*b[8+a]+math.sin(frame*.3)*4*b[a] for a in range(3)])
                dt=ctypes.c_float((1/30,1/60,1/120)[frame%3]).value;p.timer+=int(dt*4000+.5);p.ground=frame%9<6;p.under=frame%17==2;p.nos=frame%11<3;p.changing=frame%7==0;p.rear=frame%23>=18;p.damping=ctypes.c_float((frame%5)*.07).value;p.drift=ctypes.c_float((frame%3)*.03).value;p.dutch[:]=[.01*math.sin(frame),.005*math.cos(frame),0]
                world=mat(b[10],-b[8],b[9],b[11],-b[2],b[0],-b[1],b[3],b[6],-b[4],b[5],b[7],b[14],-b[12],b[13],b[15]);velocity=arr(v[2],-v[0],v[1]);anchor.top_speed=p.top
                ar=reference.anchor(anchor,world,velocity,dt);anchor=Anchor.from_buffer_copy(struct.pack('=34f',*struct.unpack('>34f',ar)))
                sample=tune.blend(struct.pack('>44f',*config.lower.fields),struct.pack('>44f',*config.upper.fields),tune.parameter(anchor.speed));t=Tuning.from_buffer_copy(struct.pack('=44f',*struct.unpack('>44f',sample)))
                cr,avg,samples,impact=reference.channels(anchor,state,t,mode,p.damping,p.drift,dt);set_channels(state,cr);state.ignore=ctypes.c_float(state.ignore-dt).value if state.ignore>0 else state.ignore;state.count=avg[2];state.cursor=avg[3];state.sum[:]=struct.unpack('>3f',avg[12:24]);state.average[:]=struct.unpack('>3f',avg[28:40]);state.impact[:]=struct.unpack('>2f',impact[:8]);state.impact_seconds[:]=struct.unpack('>2f',impact[8:]);
                samples=struct.unpack('>20f',samples)
                for a in range(5):state.samples[a][:]=samples[a*4:a*4+4]
                state.look_back=p.rear;cache=Cache.from_buffer_copy(bytes(config.cache));inp=DesiredInput(mode,p.timer,p.ground,p.under,p.nos,False,p.dutch)
                cr,space=reference.desired(anchor,state,cache,t,inp);set_channels(state,cr)
                if p.ground:state.last_grounded=p.timer
                if p.under:state.last_under=p.timer
                space=mat(*struct.unpack('>16f',space));placement,impact,gear=reference.placement(anchor,state,mode,p.timer,p.changing,dt,space);state.impact[:]=struct.unpack('>2f',impact[:8]);state.impact_seconds[:]=struct.unpack('>2f',impact[8:]);state.last_gear=struct.unpack('>I',gear)[0]
                eye,look,up=[struct.unpack_from('>3f',placement,a*12) for a in range(3)]
                reference.u.mem_write(0x60008000,struct.pack('>9f',*eye,*look,*up))
                for reg,address in [(3,0x60008100),(4,0x60008000),(5,0x6000800c),(6,0x60008018)]:reference.u.reg_write(r.UC_PPC_REG_0+reg,address)
                reference.call(0x8010af38);view=bytes(reference.u.mem_read(0x60008100,64))
                half=int(state.fov.value)>>1;reference.u.reg_write(r.UC_PPC_REG_3,half);reference.call(0x8005ce20);sine=ctypes.c_float(reference.floating(1)).value;reference.u.reg_write(r.UC_PPC_REG_3,half);reference.call(0x8005cf28);cosine=ctypes.c_float(reference.floating(1)).value;reference.putfloating(1,1);reference.putfloating(2,ctypes.c_float(sine/cosine).value);reference.call(0x8005d1f0);fov=((reference.u.reg_read(r.UC_PPC_REG_3)*2)&65535)*.0054931640625
                expected=struct.pack('>9f',eye[0]-origin[0],eye[2]-origin[1],-eye[1]-origin[2],look[0]-origin[0],look[2]-origin[1],-look[1]-origin[2],up[0],up[2],-up[1])+view+struct.pack('>f',fov)
                assert step(camera,b,v,origin,dt,ctypes.byref(p));actual=Camera();aa=Anchor();lib.test_state(camera,ctypes.byref(actual),ctypes.byref(aa),ctypes.byref(config),output)
                if channels(actual)!=channels(state):raise AssertionError(('channels',mode,frame))
                if anchor_be(aa)!=anchor_be(anchor):raise AssertionError(('anchor',mode,frame))
                if struct.pack('>26f',*output)!=expected:raise AssertionError(('output',mode,frame,[(i,struct.unpack_from('>f',expected,i*4)[0],output[i]) for i in range(26) if struct.pack('>f',output[i])!=expected[i*4:i*4+4]]))
                if bytes(actual)!=bytes(state):raise AssertionError(('remaining state',mode,frame))
                count+=1
            lib.test_free(camera)
    oracle.close();return dict(frames=count,whole_channel_states=count*13,output_float_bit_cases=count*26,patched_guest_bytes=0,source_asset_sha256=hashlib.sha256(args.asset.read_bytes()).hexdigest(),limits=['Composition of original bounded stages with explicit provider inputs; no world-query producer parity claim','Admission state seeded by native no-transition adapter; constructor transition branch excluded','Existing offline paired-single and reciprocal-estimate model limitations retained'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','elf','asset','dolphin','output'):p.add_argument('--'+n,type=Path,required=True)
    args=p.parse_args();report=verify(args);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
