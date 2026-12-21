"""Check the recovered ramps without running the renderer or loading geospatial libraries."""
import copy
import hashlib
import struct
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
import pilot_join_records as ramps


class Joins(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.doc = ramps.proof()
        cls.net, cls.tiles = ((ramps.METRO/key).read_bytes() for key in ramps.FILES)
        cls.table = {r['way']:r for r in cls.doc['joins']}

    def test_accounting(self):
        self.assertEqual((24,11,13),(self.doc['reviewed'],len(self.table),len(self.doc['withheld'])))
        self.assertEqual([82,93],self.doc['added'])
        self.assertEqual(82,sum(len(j['xy'])-2 for j in self.table.values()))
        self.assertTrue(all(r['seam_m']<.08 for r in self.table.values()))
        self.assertIn('양재',self.doc['withheld']['175369944'])
        self.assertIn('T-Data',self.doc['withheld']['996172262'])

    def test_link_evidence(self):
        row = self.table[380851174]
        self.assertEqual([438949],[r['edge'] for r in row['overpasses']])
        self.assertGreater(row['overpasses'][0]['vertical_m'],12)
        self.assertFalse(row['its']['links'])
        self.assertTrue(self.table[97847425]['t_data']['links'])
        self.assertEqual([24408,343893],self.table[910060853]['anchors'])
        self.assertEqual(686860,self.table[910060853]['continuation'])
        self.assertGreaterEqual(self.table[910060853]['marked_samples'],8)

    def test_truncation(self):
        for a,b in [(self.net[:-1],self.tiles),(self.net,self.tiles[1:])]:
            with self.assertRaises(ValueError):
                ramps.validate(self.doc,a,b)

    def test_rehashed_width_and_tile_drift(self):
        for model in [False,True]:
            doc = copy.deepcopy(self.doc)
            inputs = [bytearray(self.net),bytearray(self.tiles)]
            if model:
                struct.pack_into('<f',inputs[1],8+32,1500.)
            else:
                struct.pack_into('<f',inputs[0],20+12*doc['added'][0]+8,13.)
            doc['files'][ramps.FILES[model]] = hashlib.sha256(inputs[model]).hexdigest()
            with self.assertRaises(ValueError):
                ramps.validate(doc,*inputs)

    def test_reversed_prefix_and_wrong_grade(self):
        for field in ('edges','levels_m','xy','anchors'):
            doc = copy.deepcopy(self.doc)
            doc['joins'][0][field].reverse()
            with self.assertRaises(ValueError):
                ramps.validate(doc,self.net,self.tiles)

    def test_agent_lookup(self):
        edges = self.table[910060853]['edges']
        roads = {i:(j,None) for i,j in zip(edges,edges[1:]+[-1])}
        archive = SimpleNamespace(verify=lambda:None, evidence=lambda i:None, roads=roads,
                                  places=SimpleNamespace(starts=[dict(edge=edges[0],links=len(edges))]))
        result = ramps.inspect(archive,origin=0)
        self.assertEqual(1,result['count'])
        self.assertEqual(list(range(len(edges))),result['joins'][0]['route_steps'])
        self.assertFalse(ramps.inspect(archive,origin=0,edge=4)['count'])
        self.assertFalse(ramps.inspect(archive,edge=edges[-1],way=97847425)['count'])
        self.assertEqual(1,len(ramps.inspect(archive,way=996172262)['withheld']))
        del roads[edges[-1]]
        with self.assertRaises(ValueError):
            ramps.inspect(archive,origin=0)


if __name__=='__main__':
    unittest.main()

