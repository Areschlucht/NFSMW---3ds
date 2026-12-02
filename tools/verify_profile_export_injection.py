#!/usr/bin/env python3
"""Check every admitted factory profile survives explicit database injection."""
import argparse
import json
from pathlib import Path
from build_vehicle_runtime import export as runtime_export
from build_vehicle_dynamics import export as wheel_export
from build_vehicle_source import export as owner_export
from vehicle_attributes import VehicleAttributes

def verify(a):
    db=VehicleAttributes(a.attributes.read_bytes());manifest=json.loads((a.roster/'manifest.json').read_text())
    levels={n:0 for n in ('tires','brakes','chassis','transmission','engine','induction','nos')};count=0
    for name in sorted(manifest['profiles']):
        plain,_=runtime_export(a.attributes,a.dol,a.body_report,a.bundle,name,levels)
        injected,_=runtime_export(a.attributes,a.dol,a.body_report,a.bundle,name,levels,db=db)
        assert plain==injected==(a.roster/(name+'.nvr')).read_bytes(),name
        wheels,_=wheel_export(a.attributes,a.dol,name,levels,db=db)
        assert wheels==injected[128:464]==(a.roster/(name+'.ndp')).read_bytes(),name
        assert injected[464:620]==(a.roster/(name+'.mmp')).read_bytes(),name
        plain_owner,_=owner_export(a.attributes,a.dol,name,0)
        injected_owner,_=owner_export(a.attributes,a.dol,name,0,db=db)
        assert plain_owner==injected_owner==(a.owners/(name+'.nvp')).read_bytes(),name
        count+=1
    return dict(factory_profiles=count,nvr_matches=count,ndp_matches=count,mmp_matches=count,nvp_matches=count,
                mismatches=0,scope='Default exporter, explicit stock DB and existing admitted private factory assets are byte-identical')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','body-report','bundle','roster','owners','output'):p.add_argument('--'+name,type=Path,required=True)
    a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
