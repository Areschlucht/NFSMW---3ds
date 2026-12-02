from pathlib import Path
import copy
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from vehicle_upgrade_graph import PerformanceGraph,blend_required_component
from vehicle_export_contact import component_reference
ATTR=Path('/workspace/attachments/857a1856-1b3b-4be1-8a91-42f437324e6f/ATTRIBUTES.BIN')
DOL=Path('/workspace/attachments/b794d4be-69a9-4fd2-80cc-2be71047d056/Speed.dol')
ROLES=('tires','brakes','chassis','transmission','engine','induction','nos')
@unittest.skipUnless(ATTR.is_file() and DOL.is_file(),'private original source fixtures absent')
class UpgradeGraphTests(unittest.TestCase):
    def test_stock_identity_interior_independence_and_rejection(self):
        levels=dict.fromkeys(ROLES,0)
        with PerformanceGraph(ATTR,DOL,'cobaltss',levels) as stock:
            for role in ROLES:
                original,binding=component_reference(stock.base,stock.physical,role,0)
                actual,_=component_reference(stock.db,stock.physical,role,stock.indices[role])
                self.assertEqual(original,actual)
                self.assertEqual(stock.base.fields(original),stock.db.fields(actual))
            self.assertFalse(stock.db.overrides)
        levels['engine']=1
        with PerformanceGraph(ATTR,DOL,'cobaltss',levels) as engine:
            row,_=component_reference(engine.db,engine.physical,'engine',engine.indices['engine'])
            engine_key=row['key'];engine_fields=engine.db.fields(row)
            torque=engine.db.field_value(row,'TORQUE')
            self.assertIsNone(torque['original_bytes'])
            self.assertEqual(torque['stream'],'native-derived')
            self.assertTrue(torque['derived']['lower']['original_bytes'])
            self.assertEqual(engine.db.raw,ATTR.read_bytes())
            bad=copy.deepcopy(engine.base.classes[row['class_key']]['fields'])
            first=next(iter(bad));engine.base.classes[row['class_key']]['fields'][first]['flags']&=~2
            plan=next(p for p in engine.plan if p['name']=='engine')
            lower=engine.base.find(row['class_key'],plan['lower_reference']['collection_key'])
            upper=engine.base.find(row['class_key'],plan['upper_reference']['collection_key'])
            with self.assertRaisesRegex(ValueError,'Optional or unsupported'):
                blend_required_component(engine.base,lower,upper,.25,engine.native)
            engine.base.classes[row['class_key']]['fields']=bad
            for fraction in (0,1,float('nan')):
                with self.assertRaisesRegex(ValueError,'Endpoint fractions'):
                    blend_required_component(engine.base,lower,upper,fraction,engine.native)
        levels['tires']=1
        with PerformanceGraph(ATTR,DOL,'cobaltss',levels) as combined:
            row,_=component_reference(combined.db,combined.physical,'engine',combined.indices['engine'])
            self.assertEqual(row['key'],engine_key)
            self.assertEqual(combined.db.fields(row),engine_fields)
        levels['engine']=100
        rejected=PerformanceGraph(ATTR,DOL,'cobaltss',levels)
        with self.assertRaises(ValueError):
            with rejected:pass
        self.assertIsNone(rejected.native)
        self.assertEqual(rejected.base.raw,ATTR.read_bytes())
    def test_direct_maximum_preserves_original_upper_identity(self):
        levels=dict.fromkeys(ROLES,0);levels['engine']=4
        with PerformanceGraph(ATTR,DOL,'cobaltss',levels) as graph:
            entry=next(x for x in graph.plan if x['name']=='engine')
            self.assertEqual(entry['selection'],'original-direct-upper')
            actual,_=component_reference(graph.db,graph.physical,'engine',graph.indices['engine'])
            upper=graph.base.find('engine',entry['upper_reference']['collection_key'])
            self.assertEqual(actual,upper)
            self.assertEqual(graph.db.fields(actual),graph.base.fields(upper))
            self.assertFalse(graph.db.virtual)
