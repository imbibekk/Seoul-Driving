"""Crossing provenance and corruption checks against the deployed data."""
import copy
import tempfile
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
from pilot_client import DATA
from pilot_records import load
import pilot_walk_clocks as clocks
from pilot_walk_sites import paired,links,packed,validate_graph

METRO=ROOT/'Content/Metro'


class CrosswalkAssignmentTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.matches=paired(DATA)
        book=load(DATA/'WalkClocks.json')
        cls.proof=[(r['edge'],r['group'],r['phase'],r['site'],r['method']) for r in book['bindings']]

    def test_runtime_layout(self):
        raw=links(self.matches)
        self.assertEqual(raw,(METRO/'PilotWalkLinks.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<II',raw),(0x314c5750,931))
        self.assertEqual(len(raw),8+931*40)
        self.assertEqual(packed(DATA),(METRO/'PilotWalkSites.bin').read_bytes())
        got=list(struct.iter_unpack('<4i6f',raw[8:]))
        self.assertEqual(got,[(site,*row) for site,row in sorted(self.matches.items())])
        self.assertEqual(self.matches[16681][:3],(23403,375542,3573))
        self.assertEqual(sum(q[-1]=='crosswalk' for q in self.proof),931)
        self.assertEqual(self.matches[7117][:3],(26830,449513,1333))
        self.assertIn((449513,1333,0,7117,'crosswalk'),self.proof)
        self.assertEqual(len(clocks.verify(DATA)),len(self.proof))

    def test_invalid_assignments(self):
        changed=dict(self.matches)
        changed[16681]=changed[next(k for k in changed if k!=16681)]
        with self.assertRaisesRegex(ValueError,'ambiguous'):
            links(changed)
        with patch.object(clocks,'paired',return_value=self.matches):
            for mode in ('district pin','divided','lane end'):
                with self.subTest(mode=mode),self.assertRaisesRegex(ValueError,'Unconfirmed crosswalk'):
                    clocks.assemble(DATA,[(375542,3573,0,16681,mode)])
            removed=[r for r in self.proof if r[3]!=16681]
            with self.assertRaisesRegex(ValueError,'Missing same-record'):
                clocks.assemble(DATA,removed)
            other=next(s for s in self.matches if s!=16681)
            with self.assertRaisesRegex(ValueError,'Unconfirmed crosswalk'):
                clocks.assemble(DATA,[(375542,3573,0,other,'crosswalk')])

    def test_surveyed_signal_positions(self):
        entries=clocks.verify(DATA)
        entry=entries[360871]
        self.assertEqual((entry['site'],entry['group'],entry['phase'],entry['geometry']),
                         (5817,1090,0,'fitted B3'))
        self.assertEqual((entry['east'],entry['south'],entry['width_m']),(13371.947,9360.008,3.802))
        self.assertEqual({k for k,r in entries.items() if r['site']==2983},{203870,203871})
        with self.assertRaisesRegex(ValueError,'two-way pedestrian phase'):
            clocks.assemble(DATA,[w for w in self.proof if w[0]!=203870])
        with self.assertRaisesRegex(ValueError,'two-way pedestrian phase'):
            clocks.assemble(DATA,[(k,g,1 if k==203871 else p,t,m) for k,g,p,t,m in self.proof])

    def test_conflicting_bars(self):
        changed=dict(self.matches)
        source,_,_,*rest=changed[16681]
        changed[16681]=(source,370549,3590,*rest)
        with patch.object(clocks,'paired',return_value=changed),patch.object(
                clocks,'links',return_value=links(self.matches)):
            with self.assertRaisesRegex(ValueError,'Multiple holds'):
                clocks.assemble(DATA,self.proof)

    def test_graph_bindings(self):
        from pilot_records import sha
        import json
        with tempfile.TemporaryDirectory() as name:
            base=Path(name)
            graph=base/'graph.bin'
            graph.write_bytes(b'test input')
            ref=base/'Reference/Pilot'
            ref.mkdir(parents=True)
            (ref/'Rules.json').write_text(json.dumps(dict(graph_sha256=sha(graph))))
            city=base/'Content/Metro'
            city.mkdir(parents=True)
            path=city/'PilotCrossbars.bin'
            def bar(way):
                return struct.pack('<iiiQfii',0,8,0,way,.7,12,0)
            class Nodes:
                def __len__(self):
                    return 1
                def __getitem__(self,k):
                    return {'signal':[8]}[k]
            edge=dict(b=0,flags=0,way=57)
            with patch('pilot_rules.graph',return_value=(Nodes(),[edge])):
                records={10:(12,0,8)}
                path.write_bytes(bytes(16)+bar(57))
                validate_graph(ref,base,records)
                for bit in (2,32,64):
                    edge['flags']=bit
                    with self.assertRaisesRegex(ValueError,'grade-separated'):
                        validate_graph(ref,base,records)
                edge['flags']=0
                for payload,fault in [(bar(58),'Stale'),(bar(58)+bar(57),'Multiple holds'),
                                      (bar(57)*2,'Multiple holds'),(b'','Missing crosswalk')]:
                    path.write_bytes(bytes(16)+payload)
                    with self.assertRaisesRegex(ValueError,fault):
                        validate_graph(ref,base,records)
                graph.write_bytes(b'new input')
                with self.assertRaisesRegex(ValueError,'Mismatched graph'):
                    validate_graph(ref,base,records)

    def test_uicheon(self):
        from pilot_width_records import verify
        from pilot_uicheon_records import check,alignment,previous,CURRENT
        book=load(DATA/'Restriping.json')
        verify(DATA)
        self.assertEqual(len(check(DATA,book,METRO)['updates']),3)
        old,binary=previous(DATA,book,(METRO/'PilotLanes.bin').read_bytes())
        import hashlib
        self.assertNotIn('uicheon',old)
        self.assertNotIn(CURRENT['basis'],old['bases'])
        self.assertIn(CURRENT['basis'],book['bases'])
        self.assertEqual(old['after_sha'],hashlib.sha256(binary).hexdigest())
        self.assertEqual(book['uicheon']['previous'],old['after_sha'])
        altered=copy.deepcopy(book['uicheon']['updates'])
        altered[0]['mesh'][0][-1]+=4
        with self.assertRaises(ValueError):
            alignment(altered)
        book['uicheon']['links'][0]['pairs'][0][2]=1
        with self.assertRaisesRegex(ValueError,'directions'):
            check(DATA,book,METRO)


if __name__=='__main__':
    unittest.main()

