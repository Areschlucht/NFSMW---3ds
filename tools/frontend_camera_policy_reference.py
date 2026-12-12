#!/usr/bin/env python3
"""Bounded branch evidence for the original GarageMainScreen camera caller.

Executes two unpatched HandleTick fragments with explicit synthetic entry
state. Stops before external calls. This verifies branch/counter decisions,
not FEng package selection, attribute lookup or the full menu lifecycle.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from map_recovery_contact_reference import OriginalContactReference
from unicorn import UC_HOOK_CODE,ppc_const as r

DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
ATTR_SHA='5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c'
FE_SHA='adbb364d58f348ee95d2b59e99d0312b1bd8079d77be7bc76bd40461ee2cc9c2'
SCREENS=('mainmenu','career_master','quickrace_master','challengeseries','option_master',
         'mc_master','mycarsmanager','career_manager','career_car_select','carlot_car_select','carlot_showcase')

class PolicyReference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x803a5060,0x803a5128),(0x803a51c8,0x803a5338))
        self.stops=set();self.stop=None
        def capture(u,address,size,data):
            if address in self.stops:self.stop=address;u.emu_stop()
        self.u.hook_add(UC_HOOK_CODE,capture)

    def put(self,address,value):self.u.mem_write(address,struct.pack('>I',value&0xffffffff))
    def word(self,address):return struct.unpack('>I',bytes(self.u.mem_read(address,4)))[0]
    def number(self,address):return struct.unpack('>f',bytes(self.u.mem_read(address,4)))[0]
    def run(self,entry,stops):
        self.stop=None;self.stops=set(stops)
        self.u.emu_start(entry,0x6000fff0,count=2000)
        if self.stop is None:raise AssertionError('Branch reference did not reach a decision')
        return self.stop

    def setup(self):
        self.u.mem_write(0x60002000,bytes(0x100))
        self.u.mem_write(0x60003000,bytes(0x100))
        self.u.mem_write(0x60004000,bytes(0x100))
        self.u.mem_write(0x7000fe00,bytes(0x100))
        self.u.reg_write(r.UC_PPC_REG_1,0x7000fe00)
        self.u.reg_write(r.UC_PPC_REG_31,0x60002000)

    def idle(self,timer,user,auto,passed,orbit,debug):
        self.setup();self.put(0x6000207c,user)
        self.u.mem_write(0x60002080,struct.pack('>3f',*orbit))
        self.put(0x804390f0,timer);self.put(0x80439100,auto);self.put(0x804390fc,passed)
        self.put(0x8041eed4,debug)
        self.u.reg_write(r.UC_PPC_REG_10,0x80440000)
        stop=self.run(0x803a5060,(0x803a510c,0x803a5124))
        return {'setter':stop==0x803a510c,'timer':self.word(0x804390f0),
                'time_to_rotate':self.u.reg_read(r.UC_PPC_REG_26),
                'setter_speed':self.floating(1) if stop==0x803a510c else None}

    def target(self,changed,time_to_rotate,push):
        self.setup();key=0x12345678
        self.put(0x60002078,key+int(changed));self.put(0x60002058,push)
        self.put(0x7000fe10,0x60003000);self.put(0x7000fe28,0x60004000)
        self.u.mem_write(0x60003020,struct.pack('>f',.55))
        self.put(0x60004060,1)
        self.put(0x804390f0,99);self.put(0x804390fc,9);self.put(0x80439100,8)
        self.u.reg_write(r.UC_PPC_REG_27,0x7000fe08)
        self.u.reg_write(r.UC_PPC_REG_28,key)
        self.u.reg_write(r.UC_PPC_REG_26,int(time_to_rotate))
        stop=self.run(0x803a51c8,(0x803a52c8,0x803a52d0,0x803a5334))
        return {'branch':{0x803a52c8:'desired',0x803a52d0:'attribute-change-check',0x803a5334:'suppressed'}[stop],
                'timer':self.word(0x804390f0),'pass1':self.word(0x804390fc),'auto':self.word(0x80439100),
                'screen_key':self.word(0x60002078),'user_rotate':self.word(0x6000207c)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path)
    p.add_argument('--attributes',type=Path);p.add_argument('--frontend-attributes',type=Path)
    a=p.parse_args();raw=a.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA:raise ValueError('Unexpected original DOL')
    ref=PolicyReference(raw);idle_cases=target_cases=0
    for timer in (0,1,2,300):
        for user in (0,1):
            for auto in (0,1):
                for passed in (0,1):
                    for orbit in ((0.,0.,0.),(.25,0.,0.),(0.,-.25,0.),(0.,0.,.25)):
                        for debug in (0,1):
                            actual=ref.idle(timer,user,auto,passed,orbit,debug)
                            next_timer=timer-1 if timer>0 and not any(orbit) and not debug else timer
                            eligible=next_timer==0 and bool(user) and not auto
                            setter=eligible and bool(passed)
                            assert actual['timer']==next_timer,(actual,timer,user,auto,passed,orbit,debug)
                            assert actual['setter']==setter,(actual,timer,user,auto,passed,orbit,debug)
                            if setter:assert actual['setter_speed']==.5
                            idle_cases+=1
    for changed in (False,True):
        for rotate in (False,True):
            for push in (False,True):
                actual=ref.target(changed,rotate,push)
                expected='attribute-change-check' if not changed and not rotate else 'suppressed' if push else 'desired'
                assert actual['branch']==expected,(changed,rotate,push,actual)
                if changed or rotate:
                    assert actual['timer']==33 and actual['screen_key']==0x12345678 and actual['user_rotate']==1
                    assert actual['pass1']==int(not changed) and actual['auto']==(0 if changed else 8)
                else:assert actual['timer']==99 and actual['screen_key']==0x12345678 and actual['user_rotate']==0
                target_cases+=1
    # This shipped function is a constant false, not a missing implementation.
    assert ref.dol.read(0x803a4880,8)==bytes.fromhex('386000004e800020')
    result={'schema':1,'original_dol_sha256':DOL_SHA,'idle_branch_cases':idle_cases,
            'target_branch_cases':target_cases,'mismatches':0,'have_attributes_changed':'constant false in shipped binary',
            'limits':'Two unpatched HandleTick fragments; explicit synthetic caller state; stops before external calls; not whole FEng menu lifecycle'}
    if bool(a.attributes)!=bool(a.frontend_attributes):p.error('Both attribute inputs are required together')
    if a.attributes:
        from vehicle_attributes import VehicleAttributes
        from vehicle_vlt_hash import vlt_hash
        base=a.attributes.read_bytes();frontend=a.frontend_attributes.read_bytes()
        if hashlib.sha256(base).hexdigest()!=ATTR_SHA or hashlib.sha256(frontend).hexdigest()!=FE_SHA:
            raise ValueError('Unexpected supplied attribute source')
        db=VehicleAttributes(frontend,('cam_angle','cam_user_rotate'),dependency=VehicleAttributes(base))
        source_screens={}
        for name in SCREENS:
            row=db.collections[(vlt_hash('frontend'),vlt_hash(name))]
            camera=db.field_value(row,'cam_angle')['value']['collection_key']
            rotate=db.field_value(row,'cam_user_rotate')
            source_screens[name]={'camera':db.label(camera),'camera_key':f'{camera:08x}',
                                  'cam_user_rotate':rotate}
        result['screen_attributes']={'frontend_sha256':FE_SHA,'dependency_sha256':ATTR_SHA,'screens':source_screens}
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))

if __name__=='__main__':main()
