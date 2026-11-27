import shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class WheelWorldTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
 def test_bounded_original_query_lifetime(self):
  with tempfile.TemporaryDirectory() as td:
   exe=Path(td)/'test'
   subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/p) for p in ('mw_wheel_world.c','world_collision_query.c','mw_gekko_math.c','mw_physics_contact_frame.c')],str(ROOT/'tests/test_wheel_world.c'),'-lm','-o',str(exe)],check=True)
   subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
