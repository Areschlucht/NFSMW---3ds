"""Private-fixture source policy and malformed-pack contract checks."""
import ctypes as C
import itertools
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest
import zlib
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=Path(os.environ.get('NFSMW_CAREER_PROGRESSION','/workspace/port-research/career-progression/native-v1/career-progression.ncp'))
class Pack(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('refs',C.c_uint32)]
class Bin(C.Structure):_fields_=[(name,C.c_uint32) for name in ('key','index','required_wins','required_challenges','required_bounty','world_first','world_count','boss_first','boss_count','initial_first','initial_count')]
class Race(C.Structure):_fields_=[('key',C.c_uint32),('cash',C.c_uint32)]
class CareerProgressionTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
 def test_source_lists_thresholds_and_corruption(self):
  if not FIXTURE.is_file():self.skipTest('private NCP fixture unavailable')
  with tempfile.TemporaryDirectory() as directory:
   lib=Path(directory)/'policy.so'
   subprocess.run(['cc','-shared','-fPIC','-O2','-std=c11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_career_progression.c'),'-o',str(lib)],check=True)
   c=C.CDLL(str(lib));c.mw_career_progression_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];c.mw_career_progression_open.restype=C.c_bool
   c.mw_career_progression_bin.argtypes=[C.POINTER(Pack),C.c_uint,C.POINTER(Bin)];c.mw_career_progression_bin.restype=C.c_bool
   c.mw_career_progression_race.argtypes=[C.POINTER(Pack),C.c_uint,C.c_uint,C.c_uint,C.POINTER(Race)];c.mw_career_progression_race.restype=C.c_bool
   c.mw_career_progression_initial.argtypes=[C.POINTER(Pack),C.c_uint,C.c_uint32];c.mw_career_progression_initial.restype=C.c_bool
   c.mw_career_progression_rival_ready.argtypes=[C.POINTER(Bin),C.c_uint32,C.c_uint32,C.c_uint32];c.mw_career_progression_rival_ready.restype=C.c_bool
   raw=FIXTURE.read_bytes();buffer=C.create_string_buffer(raw);p=Pack()
   self.assertTrue(c.mw_career_progression_open(C.byref(p),buffer,len(raw)))
   for index in range(1,17):
    b=Bin();self.assertTrue(c.mw_career_progression_bin(C.byref(p),index,C.byref(b)));self.assertEqual(b.index,index)
    requirements=(b.required_wins,b.required_challenges,b.required_bounty)
    for values in itertools.product(*[sorted({max(0,v-1),v,v+1}) for v in requirements]):
     self.assertEqual(c.mw_career_progression_rival_ready(C.byref(b),*values),all(v>=r for v,r in zip(values,requirements)))
   b=Bin();self.assertTrue(c.mw_career_progression_bin(C.byref(p),15,C.byref(b)))
   self.assertEqual((b.required_wins,b.required_challenges,b.required_bounty),(3,3,20000))
   self.assertEqual((b.world_count,b.boss_count,b.initial_count),(3,2,3))
   initial=[]
   for i in range(b.initial_count):
    r=Race();self.assertTrue(c.mw_career_progression_race(C.byref(p),15,2,i,C.byref(r)));initial.append(r.key);self.assertEqual(r.cash,1500)
   self.assertEqual(initial,[0x8005864a,0xfb37e4ed,0x96b4a884])
   self.assertFalse(c.mw_career_progression_initial(C.byref(p),15,0xdcb04c3e))
   saved=bytes(p)
   for offset in range(len(raw)):
    bad=bytearray(raw);bad[offset]^=1;badbuffer=C.create_string_buffer(bytes(bad))
    self.assertFalse(c.mw_career_progression_open(C.byref(p),badbuffer,len(bad)));self.assertEqual(bytes(p),saved)
   for offset,value in [(128+4,99),(128+20,0xffffffff),(128+24,0xffffffff),(128+44,1)]:
    bad=bytearray(raw);struct.pack_into('<I',bad,offset,value);struct.pack_into('<I',bad,12,zlib.crc32(bad[16:]));badbuffer=C.create_string_buffer(bytes(bad))
    self.assertFalse(c.mw_career_progression_open(C.byref(p),badbuffer,len(bad)));self.assertEqual(bytes(p),saved)
if __name__=='__main__':unittest.main()
