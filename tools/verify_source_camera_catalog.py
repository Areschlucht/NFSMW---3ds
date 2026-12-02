#!/usr/bin/env python3
"""Verify native camera coverage and source profile/cache values for all cars."""
import argparse
import ctypes as C
import json
import struct
import subprocess
import tempfile
from pathlib import Path
from camera_recovery_verify import Reference, LABELS
from camera_recovery_export import FIELDS
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
from verify_source_chase import Asset, Config
from stage_opening_runtime import catalog_rows

ROOT=Path(__file__).resolve().parents[1]
def verify(a):
    db=VehicleAttributes(a.attributes.read_bytes(),LABELS)
    ref=Reference(a.dol.read_bytes());data=a.asset.read_bytes();cases=0
    rows=[r for r in db.collections.values() if r['class_key']==vlt_hash('ecar')]
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'camera.so'
        names=['mw_chase_source','mw_original_camera_profile','mw_original_camera_direction',
               'mw_original_camera_tuning','mw_original_camera_cubic','mw_gekko_math']
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
                        '-shared','-fPIC','-I'+str(ROOT/'include'),
                        *[str(ROOT/'source_bmw'/(n+'.c')) for n in names],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_chase_asset_open.argtypes=[C.POINTER(Asset),C.c_void_p,C.c_size_t]
        lib.mw_chase_asset_open.restype=C.c_bool
        lib.mw_chase_asset_vehicle.argtypes=[C.POINTER(Asset),C.c_uint32,C.c_uint,C.c_int,C.c_float,C.POINTER(Config)]
        lib.mw_chase_asset_vehicle.restype=C.c_bool
        raw=C.create_string_buffer(data);asset=Asset();assert lib.mw_chase_asset_open(C.byref(asset),raw,len(data))
        assert asset.count==len(rows)
        for car in rows:
            for mode,key in enumerate(FIELDS):
                target=db.field_value(car,key)['value'];fields=db.fields(db.find(target['class_key'],target['collection_key']))
                values=[v for field in ('ANGLE','LAG','HEIGHT','LATOFFSET','FOV','STIFFNESS','TILTING') for v in fields[field]['value']['values']]
                expected=struct.pack('<12f2I',*values)
                for view in (0,3):
                    config=Config();assert lib.mw_chase_asset_vehicle(C.byref(asset),car['key'],mode,view,1,C.byref(config))
                    assert bytes(config.profile)==expected,(db.label(car['key']),mode,'profile')
                    actual=(config.cache.angle,config.cache.lag,config.cache.height,config.cache.lat,
                            config.cache.fov,config.cache.stiffness,config.cache.tilting,config.cache.index)
                    original=ref.profile(config.profile,view,1)
                    assert struct.pack('>H3fHfHI',*actual)==struct.pack('>H3fHfHI',*original),(db.label(car['key']),mode,view)
                    cases+=1
        catalog=catalog_rows(a.catalog.read_bytes())
        for name,row in catalog.items():
            key=struct.unpack_from('<I',row,4)[0];config=Config()
            assert lib.mw_chase_asset_vehicle(C.byref(asset),key,3,0,1,C.byref(config)),name
        return dict(source_ecars=len(rows),native_catalog_models=len(catalog),profile_and_original_cache_cases=cases,
                    limits=['Coverage and original profile-cache comparisons; not complete chase world queries or constructor transitions'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('attributes','dol','asset','catalog','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
