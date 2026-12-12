#!/usr/bin/env python3
"""Compare native scroller poses with unpatched original PositionOption.

Original FEng image center/size/top-left/color setters run on a scriptless
image fixture; controller base-key mutation and message effects stay separate.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from map_recovery_contact_reference import OriginalContactReference
from camera_recovery_cubic_verify import CubicReference,packed
from unicorn import ppc_const as R


class Cubic(C.Structure):
    _fields_=[('value',C.c_float),('derivative',C.c_float),('target',C.c_float),('target_derivative',C.c_float),('cubic',C.c_float*4),('progress',C.c_float),('duration',C.c_float),('state',C.c_int16),('mode',C.c_int16)]


class Slot(C.Structure):
    _fields_=[('relative_x',C.c_float),('width',C.c_float),('height',C.c_float),('grey',C.c_bool)]


class Scroller(C.Structure):
    _fields_=[('offset',Cubic)]+[(s,C.c_float) for s in ('center_x','center_y','width','spacing','fade','fade_max')]+[(s,C.c_uint32) for s in ('idle_color','fade_color','choice_count','selected')]+[(s,C.c_bool) for s in ('changed','fading_in','fading_out','allow_color','delay')]+[('slots',Slot*64)]


class Pose(C.Structure):
    _fields_=[(s,C.c_float) for s in ('center_x','center_y','width','height','top_left_y','scale')]+[('color_argb',C.c_uint32),('visible',C.c_bool),('color_valid',C.c_bool)]


class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x80172df4,0x80172ed4),(0x8005c5f4,0x8005c634),(0x80172fbc,0x8017354c),(0x80130bb8,0x80130ca8),
            (0x80131060,0x80131378),(0x80131790,0x801318e8),
            (0x80131d68,0x80131dd4),(0x80131f40,0x80131f84),
            (0x801893ec,0x80189978),(0x801899c4,0x80189b18),
            (0x8018fdf0,0x8018fe18),(0x8018fec8,0x8018ffb0),(0x8013edf4,0x8013ee14),(0x80188b78,0x80188bcc),(0x80189ba8,0x80189c7c))
        self.u.reg_write(R.UC_PPC_REG_13,0x80506dc0);self.u.reg_write(R.UC_PPC_REG_2,0x80516dc0)
        self.selected_call=False

    def _hook(self,u,address,size,data):
        if address==0x80172c04:
            self.selected_call=True;u.mem_write(0x60000008,struct.pack('>I',u.reg_read(R.UC_PPC_REG_4)));u.reg_write(R.UC_PPC_REG_3,1);u.reg_write(R.UC_PPC_REG_PC,u.reg_read(R.UC_PPC_REG_LR));return
        return super()._hook(u,address,size,data)

    def scroll(self,s,direction):
        u=self.u;state=bytearray(0x11c);count=s.choice_count+4
        pointer=lambda i:0x60001000+i*96
        struct.pack_into('>III',state,0,pointer(0),pointer(count-1),pointer(s.selected+2))
        struct.pack_into('>I',state,0x34,0x60005000);struct.pack_into('>II',state,0x38,pointer(1),pointer(count-2));struct.pack_into('>I',state,0xd4,4)
        u.mem_write(0x60000000,bytes(state));vtable=bytearray(128);struct.pack_into('>I',vtable,0x5c,0x80172c04);u.mem_write(0x60005000,bytes(vtable))
        for i in range(count):
            option=bytearray(96);struct.pack_into('>II',option,0,pointer(i+1) if i+1<count else 0x60000000,pointer(i-1) if i else 0x60000000);struct.pack_into('>I',option,0x1c,s.slots[i].grey);u.mem_write(pointer(i),bytes(option))
        self.selected_call=False
        for reg,value in ((R.UC_PPC_REG_1,0x7000ff00),(R.UC_PPC_REG_3,0x60000000),(R.UC_PPC_REG_4,direction&0xffffffff),(R.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x80172df4,0x6000fff0,count=10000)
        if u.reg_read(R.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original nonwrap scroller budget')
        chosen=struct.unpack('>I',bytes(u.mem_read(0x60000008,4)))[0]
        return self.selected_call,(chosen-0x60001000)//96-2

    def pose(self,s,index):
        state=bytearray(0x11c)
        for at,value in ((0xa4,s.offset.value),(0xe8,s.center_x),(0xec,s.center_y),(0xe0,s.width),(0xf8,s.fade),(0xfc,s.fade_max)):struct.pack_into('>f',state,at,value)
        for at,value in ((0xd0,1),(0x100,s.allow_color),(0x104,s.fading_in),(0x108,s.fading_out),(0x114,s.idle_color),(0x118,s.fade_color)):struct.pack_into('>I',state,at,int(value))
        slot=s.slots[index];option=bytearray(96);struct.pack_into('>I',option,12,0x60002000)
        for at,value in ((0x10,slot.relative_x),(0x28,slot.width),(0x2c,slot.height)):struct.pack_into('>f',option,at,value)
        struct.pack_into('>I',option,0x1c,slot.grey)
        obj=bytearray(128);struct.pack_into('>II',obj,0x18,1,0x40000000);struct.pack_into('>I',obj,0x2c,0x60004000)
        data=struct.pack('>4i13f4f',100,150,200,255,0,0,0,11,12,13,0,0,0,1,64,64,1,0,0,1,1)
        u=self.u;u.mem_write(0x60000000,bytes(state));u.mem_write(0x60001000,bytes(option));u.mem_write(0x60002000,bytes(obj));u.mem_write(0x60004000,data)
        for reg,value in ((R.UC_PPC_REG_1,0x7000ff00),(R.UC_PPC_REG_3,0x60000000),(R.UC_PPC_REG_4,0x60001000),(R.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x801730bc,0x6000fff0,count=50000)
        if u.reg_read(R.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original scroller pose budget')
        data=bytes(u.mem_read(0x60004000,84));flags=struct.unpack('>I',bytes(u.mem_read(0x6000201c,4)))[0]
        bgra=struct.unpack_from('>4I',data)
        return data[28:36]+data[56:64],(bgra[3]<<24|bgra[2]<<16|bgra[1]<<8|bgra[0]),not bool(flags&1)


def verify(args):
    raw=args.dol.read_bytes();assert hashlib.sha256(raw).hexdigest()=='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-scroller-') as tmp:
        library=Path(tmp)/'scroller.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-I'+str(root/'include'),str(root/'source_bmw/mw_feng_scroller.c'),str(root/'source_bmw/mw_original_camera_cubic.c'),'-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library));lib.mw_feng_scroller_init.argtypes=[C.POINTER(Scroller),C.c_float,C.c_float,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_uint32,C.c_uint32];lib.mw_feng_scroller_init.restype=C.c_bool
        lib.mw_feng_scroller_pose.argtypes=[C.POINTER(Scroller),C.c_uint32,C.POINTER(Pose)];lib.mw_feng_scroller_pose.restype=C.c_bool
        lib.mw_feng_scroller_frame.argtypes=[C.POINTER(Scroller),C.c_float,C.POINTER(Pose),C.c_size_t];lib.mw_feng_scroller_frame.restype=C.c_bool
        lib.mw_feng_scroller_move.argtypes=[C.POINTER(Scroller),C.c_int];lib.mw_feng_scroller_move.restype=C.c_bool
        widths=(C.c_float*10)(*[64]*10);heights=(C.c_float*10)(*[64]*10);rng=random.Random(0x801730bc);ref=Reference(raw);cubic_ref=CubicReference(raw)
        cases=0
        for case in range(args.cases):
            s=Scroller();assert lib.mw_feng_scroller_init(C.byref(s),rng.uniform(-350,350),rng.uniform(-350,350),widths,heights,6,0)
            s.offset.value=rng.uniform(-900,200);s.fade=rng.randrange(10);s.fading_in=case%3==0;s.fading_out=case%3==1;s.idle_color=rng.getrandbits(32);s.fade_color=rng.getrandbits(32)
            index=case%10;s.slots[index].grey=case%7==0
            if case%2:s.slots[index].width=rng.uniform(8,160);s.slots[index].height=rng.uniform(8,160)
            expected,color,visible=ref.pose(s,index);out=Pose();assert lib.mw_feng_scroller_pose(C.byref(s),index,C.byref(out))
            actual=struct.pack('>4f',out.center_x,out.center_y,out.width,out.height)
            if actual!=expected or out.color_argb!=color or out.visible!=visible:
                raise AssertionError((case,struct.unpack('>4f',expected),struct.unpack('>4f',actual),hex(color),hex(out.color_argb),visible,out.visible))
            cases+=1
        moves=0
        for case in range(512):
            s=Scroller();assert lib.mw_feng_scroller_init(C.byref(s),0,0,widths,heights,6,case%6)
            for i in range(6):s.slots[i+2].grey=bool(rng.randrange(3)==0)
            s.changed=False;direction=-1 if case%2 else 1
            changed,selected=ref.scroll(s,direction)
            native=bool(lib.mw_feng_scroller_move(C.byref(s),direction))
            assert native==changed and s.selected==selected,(case,changed,selected,native,s.selected)
            moves+=1
        # Source six-choice layout: each nonwrap step traverses five positions,
        # then boundary movement leaves the complete state untouched.
        s=Scroller();assert lib.mw_feng_scroller_init(C.byref(s),0,0,widths,heights,6,0)
        assert [s.slots[i].relative_x for i in range(10)]==[i*59 for i in range(10)]
        assert s.offset.value==-118
        poses=(Pose*10)();frames=0
        for direction in (1,-1):
            for step in range(5):
                assert lib.mw_feng_scroller_move(C.byref(s),direction)
                for tick in range(20):
                    before=Scroller.from_buffer_copy(s);expected=[ref.pose(before,i) for i in range(10)]
                    if before.changed:
                        before.offset.target=-before.slots[before.selected+2].relative_x
                        if before.offset.target!=before.offset.value:before.offset.state=2
                    cubic_expected=cubic_ref.step(before.offset,C.c_float(1/60).value,0,0)
                    assert lib.mw_feng_scroller_frame(C.byref(s),C.c_float(1/60),poses,10)
                    assert packed(s.offset)==cubic_expected
                    for i,p in enumerate(poses):assert struct.pack('>4f',p.center_x,p.center_y,p.width,p.height)==expected[i][0] and p.color_argb==expected[i][1] and p.visible==expected[i][2]
                    frames+=1
            previous=bytes(s);assert not lib.mw_feng_scroller_move(C.byref(s),direction);assert bytes(s)==previous
        # Capacity/clock failures preserve every published pose and channel.
        invalid=0
        for dt,capacity in ((float('nan'),10),(-1,10),(1.01,10),(0,9)):
            old=bytes(s);before=bytes(poses)
            assert not lib.mw_feng_scroller_frame(C.byref(s),dt,poses,capacity)
            assert bytes(s)==old and bytes(poses)==before;invalid+=1
        s.delay=True;old=bytes(s);before=bytes(poses)
        assert lib.mw_feng_scroller_frame(C.byref(s),1/60,poses,10)
        assert bytes(s)==old and bytes(poses)==before
        return {'schema':1,'position_option_cases':cases,'animated_frames':frames,'animated_slot_poses':frames*10,'original_cubic_states':frames,'original_scroll_decisions':moves,'bit_mismatches':0,'scope':'Original PositionOption/Scale/UpdateFade, native cubic and nonwrap Scroll decisions; image setters run on scriptless objects, selection effects/controller key mutation/focus messages excluded'}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--cases',type=int,default=2048);p.add_argument('--output',type=Path);args=p.parse_args();result=verify(args)
    if args.output:args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))


if __name__=='__main__':main()
