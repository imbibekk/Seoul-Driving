"""Exercise the survey writer and agent parser on the same synthetic street."""
import copy
from contextlib import ExitStack
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import numpy as np
from shapely.geometry import LineString

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pilot_records import sha, load, rows
from pilot_stripes import measurements
from pilot_street_records import Checks
from pilot_direction_checks import FILE,compare


class DirectionRoundTrip(unittest.TestCase):
    def setUp(self):
        stack=ExitStack()
        self.addCleanup(stack.close)
        p=self.p=Path(stack.enter_context(tempfile.TemporaryDirectory()))
        def write(name,obj):
            (p/name).write_text(json.dumps(obj))
        self.write=write
        (p/'Evidence.csv').write_text('edge,road,start_x,start_y,end_x,end_y,lanes\n0,테스트로,0,0,10,0,4\n')
        (p/'Starts.csv').write_text('id,path_hash\ntest,abc\n')
        (p/'Positions.csv').write_text('id,samples\ntest,5\n')
        (p/'graph.bin').write_bytes(b'test graph')
        (p/'CurrentLines.csv').write_text('test\n')
        write('CurrentLines.json',dict())
        write('Rules.json',dict(graph_sha256=sha(p/'graph.bin')))
        self.national=p/'roads.jsonl'
        with self.national.open('w') as f:
            for key,coords in [('111',[(0,2),(10,2)]),('222',[(10,-2),(0,-2)])]:
                print(json.dumps([0,[key,2,'테스트로',0,'000','0'],LineString(coords).wkb_hex]),file=f)
        write('LaneChoices.json',dict(national=sha(self.national)))
        write('Run.json',dict(count=1,samples_sha256='xyz'))
        write('Positions.json',dict(evidence=sha(p/'Evidence.csv'),starts=sha(p/'Starts.csv'),
                measurements=[dict(count=1,sha256='xyz')],inputs={},samples=5,count=1,partial=False))
        ref=np.array([(0,10,1.,(0.,0.),(1.,0.),12.,10.)],dtype=[('first','i4'),('count','i4'),('step','f4'),
                    ('start','f4',(2,)),('direction','f4',(2,)),('width','f4'),('length','f4')])
        sec=np.array([(0.,11,-6.,12,6.,13)]*10,dtype=[('centre','f4'),('mid','i4'),('left','f4'),
                         ('l_id','i4'),('right','f4'),('r_id','i4')])
        sec[4]['centre']=2.5  # intentionally outside both national directions
        self.profile=p/'Sections.npz'
        np.savez(self.profile,ref=ref,sections=sec,city=False,evidence=sha(p/'Evidence.csv'),
                 graph=sha(p/'graph.bin'),register=sha(p/'CurrentLines.csv'))
        stream=np.array([(0,0,xy)for xy in [(1.,-1.),(3.,-1.),(4.,1.),(5.,6.9),(6.,1.)]],
                         dtype=[('index','i4'),('edge','i4'),('xy','f4',(2,))])
        profile={12:dict(kind=7),11:dict(kind=1),13:dict(kind=10)}
        stack.enter_context(patch('pilot_client.DATA',p))
        for name,value in [('pilot_rules.graph',(None,[dict(lanes=4)])),
                ('pilot_positions.read_measurements',(stream,[dict(index=0)])),('pilot_positions.signature',{}),
                ('pilot_street_records.updates',{}),('pilot_street_records.verify_facilities',profile),
                ('pilot_corridor_records.alternatives',{}),('pilot_corridor_records.applied',{})]:
            stack.enter_context(patch(name,return_value=value))
        self.run_checks(True)

    def run_checks(self,with_links):
        measurements(self.p,self.profile,[self.p],self.p,national=self.national if with_links else None)

    def page(self):
        return Checks(self.p,self.p,list(rows(self.p/'Starts.csv')),{},full=True).page(0)

    def test_real_columns_and_selection(self):
        page=self.page()
        self.assertEqual(page['total_flags'],3)
        self.assertEqual(page['national'],dict(paired_its=4,divider_within_75cm=3,lane_counts_match=4,divider_outside_pair=1))
        a,b,c=page['items']
        self.assertEqual((a['east_m'],a['south_m'],a['sample']),(3.,-1.,1))
        self.assertEqual(a['national']['finding'],'left of both estimates')
        self.assertEqual(b['national']['finding'],'left of city line only')
        self.assertTrue(b['national']['divider_outside_pair'])
        self.assertEqual(c['national']['finding'],'past right marking')
        self.assertEqual(c['beyond_m'],.9)
        self.assertFalse(compare(('1',2,4.,'2',1,-4.,0.,5.,4),1.,'right')['lane_counts_match'])
        self.run_checks(False)
        self.assertFalse((self.p/FILE).exists())
        self.assertNotIn('national',self.page())
        self.write(FILE,{})
        with self.assertRaisesRegex(ValueError,'Unbound'):
            self.page()

    def test_observations_are_bound(self):
        orig=load(self.p/FILE)
        self.write(FILE,{})
        with self.assertRaisesRegex(ValueError,'changed'):
            self.page()
        for issue,change in [
                ('another survey',lambda doc:doc.update(street='changed')),
                ('direction pair',lambda doc:doc['flags'][0].__setitem__(4,'222')),
                ('direction pair',lambda doc:doc['flags'][0].__setitem__(12,1)),
                ('Offsets differ',lambda doc:doc['flags'][0].__setitem__(3,-2.)),
                ('Unknown or duplicated',lambda doc:doc['flags'].append(doc['flags'][-1])),
                ('Unknown or duplicated',lambda doc:doc['flags'][0].__setitem__(2,9999)),
                ('Inconsistent',lambda doc:doc['counts'][0].__setitem__(1,5)),
                ('Incomplete',lambda doc:doc['flags'].pop()),
                ('Incomplete',lambda doc:doc['counts'][0].__setitem__(3,0))]:
            with self.subTest(issue=issue):
                doc=copy.deepcopy(orig)
                change(doc)
                self.write(FILE,doc)
                meta=load(self.p/'StreetChecks.json')
                meta['files'][FILE]=sha(self.p/FILE)
                self.write('StreetChecks.json',meta)
                with self.assertRaisesRegex(ValueError,issue):
                    self.page()


if __name__=='__main__':
    unittest.main()

