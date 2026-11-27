import ctypes as C
import importlib.util
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zlib
ROOT=Path(__file__).resolve().parents[1]
PACK=Path('/workspace/port-research/career-rivals/native-v1/career-rivals.ncb')
class Pack(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('crc',C.c_uint32)]
class Rival(C.Structure):_fields_=[('bin',C.c_uint),('key',C.c_uint32),('sms',C.c_uint32),('keys',C.c_uint32*8),('text',C.c_char_p*8)]
class RivalsTests(unittest.TestCase):
 @unittest.skipUnless(PACK.exists(),'private original rival text unavailable')
 def test_packet_boundaries_and_original_text_paging(self):
  with tempfile.TemporaryDirectory() as directory:
   lib=Path(directory)/'rivals.so';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_career_rivals.c'),'-o',str(lib)],check=True);f=C.CDLL(str(lib));f.mw_career_rivals_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];f.mw_career_rivals_open.restype=C.c_bool;f.mw_career_rivals_get.argtypes=[C.POINTER(Pack),C.c_uint,C.POINTER(Rival)];f.mw_career_rivals_get.restype=C.c_bool;f.mw_career_rivals_text_page.argtypes=[C.c_char_p,C.c_uint,C.c_void_p,C.POINTER(C.c_bool)];f.mw_career_rivals_text_page.restype=C.c_bool
   raw=PACK.read_bytes();buf=C.create_string_buffer(raw);pack=Pack();self.assertTrue(f.mw_career_rivals_open(C.byref(pack),buf,len(raw)));r=Rival()
   for b in range(1,16):
    self.assertTrue(f.mw_career_rivals_get(C.byref(pack),b,C.byref(r)));self.assertEqual(r.bin,b)
    for field in range(8):
     if not r.text[field]:continue
     # Every source nonspace/nonparagraph glyph survives paging, including
     # words split at width38. This catches skipped/duplicated wrap tails.
     lines=((C.c_char*40)*6)();last=C.c_bool();page=0;seen=b''
     while True:
      self.assertTrue(f.mw_career_rivals_text_page(r.text[field],page,lines,C.byref(last)));seen+=b''.join(bytes(x).split(b'\0')[0] for x in lines)
      if last.value:break
      page+=1;self.assertLess(page,20)
     source=r.text[field].replace(b'^',b'').replace(b' ',b'').replace(b'\n',b'')
     for quote in (0x82,0x83,0x91,0x92):source=source.replace(bytes([quote]),b"'")
     source=bytes(c if 32<=c<127 else 32 for c in source).replace(b' ',b'')
     self.assertEqual(seen.replace(b' ',b''),source)
   self.assertFalse(f.mw_career_rivals_get(C.byref(pack),0,C.byref(r)));self.assertFalse(f.mw_career_rivals_get(C.byref(pack),16,C.byref(r)))
   for length in (0,128,1267,len(raw)-1):self.assertFalse(f.mw_career_rivals_open(C.byref(Pack()),buf,length))
   mutations=((24,0xffffffff),(28,0xffffffff),(128,16),(128+8,150),(128+44,0xffffffff),(128+48,1))
   for offset,value in mutations:
    bad=bytearray(raw);struct.pack_into('<I',bad,offset,value);struct.pack_into('<I',bad,12,zlib.crc32(bad[16:]));copy=C.create_string_buffer(bytes(bad));self.assertFalse(f.mw_career_rivals_open(C.byref(Pack()),copy,len(bad)),(offset,value))
if __name__=='__main__':unittest.main()
