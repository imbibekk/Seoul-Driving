"""Interrogate the packed tunnel arcs and check survey provenance offline."""
import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
import pilot_canopies as roofs
import pilot_shared_passages as tunnels
import pilot_rooftops as crossings
import pilot_span_records as raised
from pilot_client import DATA


class TunnelRecords(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ledger=tunnels.proof()
        cls.pages=roofs.proof()
        cls.halls=json.loads((DATA/'Spans.json').read_bytes())['structures']

    def test_terminal_subdivision(self):
        level=self.pages['upper']
        meshes=level['mesh']
        self.assertEqual(43,len(meshes))
        ramp=[m for m in meshes if m[2]==roofs.RAMP]
        self.assertEqual(list(range(1,11)),[r[1] for r in ramp])
        ties={i:z for i,x,y,old,z in level['ties']}
        self.assertTrue(all(ties[row[-1]]>ties[row[-2]] for row in ramp))
        self.assertAlmostEqual(ties[ramp[-1][-1]],roofs.DECK)
        self.assertEqual(roofs.BASE_NODE,ramp[0][-2])
        for a,b in zip(ramp,ramp[1:]):
            self.assertEqual(a[-1],b[-2])
            self.assertEqual(a[4],b[3])

    def test_misaligned_terminal(self):
        for key in ('end','direction','duplicated','tile'):
            rec=copy.deepcopy(self.pages['upper'])
            mesh=rec['mesh']
            if key=='end':mesh[-1][4][0]+=.08
            if key=='direction':mesh[-1][-1],mesh[-1][-2]=mesh[-1][-2],mesh[-1][-1]
            if key=='duplicated':mesh[-1]=mesh[-2]
            if key=='tile':rec['tile']='0'*64
            with self.assertRaises(ValueError):
                roofs.validate_deck(rec)

    def test_map_layers(self):
        doc=crossings.proof()
        self.assertEqual(10,len(doc['sites']))
        self.assertEqual(21,sum(len(s['paths']) for s in doc['sites']))
        self.assertEqual([64,65],[s['strip'] for s in crossings.inspect(1464128196)['sites']])
        self.assertEqual(3,len(doc['parking']['bays']))
        self.assertGreater(doc['structure']['base_m'],doc['structure']['max_slab_m'])

    def test_wrong_roof_branch(self):
        doc=crossings.proof()
        doc['sites'][1]['paths'][1]['connected_at']=[0,0]
        with self.assertRaisesRegex(ValueError,'Disconnected'):
            crossings.verify(doc,crossings.lines(DATA))

    def test_unbound_bays(self):
        doc=crossings.proof()
        a,b,c,d=doc['parking']['bounds']
        for bay in doc['parking']['bays']:
            x,y=bay['centre']
            self.assertTrue(a+1.2<x<c-1.2 and b+2.9<y<d-2.9)

    def test_packed_pairs(self):
        paths=tunnels.read_pairs(self.ledger,tunnels.METRO)
        self.assertEqual(len(paths),len(tunnels.SECTIONS))
        self.assertEqual(sum(len(a)+len(b) for a,b in paths),self.ledger['added_edges'])
        for a,b in paths:
            self.assertEqual(len(a),len(b))
            self.assertFalse(set(a).intersection(b))

    def test_missing_reverse(self):
        raw=bytearray((tunnels.METRO/tunnels.BINS[0]).read_bytes())
        start=20+12*self.ledger['added_nodes']
        # Duplicate an arc, leaving valid size, counts and range.
        raw[start:start+32]=raw[start+32:start+64]
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp)
            (base/tunnels.BINS[0]).write_bytes(raw)
            with self.assertRaisesRegex(ValueError,'duplicate'):
                tunnels.read_pairs(self.ledger,base)

    def test_bad_portal(self):
        damaged=copy.deepcopy(self.ledger)
        damaged['facilities'][0]['anchors'][0]['osm_node']+=1
        with self.assertRaisesRegex(ValueError,'shared intersection'):
            tunnels.read_pairs(damaged,tunnels.METRO)

    def test_bad_lane_count(self):
        damaged=copy.deepcopy(self.ledger)
        damaged['facilities'][0]['its'][1]['lanes']=[77]
        with self.assertRaisesRegex(ValueError,'Lane or speed'):
            tunnels.read_pairs(damaged,tunnels.METRO)

    def test_clearance(self):
        damaged=copy.deepcopy(self.ledger)
        damaged['facilities'][0]['crossing_roads'][0]['gap_m']=4.1
        with self.assertRaisesRegex(ValueError,'separation'):
            tunnels.read_pairs(damaged,tunnels.METRO)

    def test_rail_yard(self):
        self.assertEqual(len(self.pages['yard']),3)
        for site in self.pages['yard']:
            self.assertEqual(site['road'],801008454)
            self.assertGreater(site['base_m'],site['rail_top_max_m']+.21)
        canopy=next(s for s in self.pages['sites'] if s['footprints']==[roofs.EUN])
        self.assertEqual(canopy['replacement']['key'],[-7,-2,684])
        self.assertAlmostEqual(canopy['roads'][0]['overlap_m'],77.25,places=1)
        self.assertTrue({232137,232139}.issubset(canopy['intersecting_edges']))

    def test_station(self):
        data=copy.deepcopy(self.halls)
        self.assertEqual(raised.encode(data),(tunnels.METRO/'PilotSpans.bin').read_bytes())
        shell=next(item for item in data if 'platform' in item)
        self.assertEqual(shell['way'],330258695)
        self.assertGreater(shell['clearance_m'],5.5)
        shell['platform']['tracks'].pop()
        with self.assertRaisesRegex(ValueError,'Jungnang'):
            raised.encode(data)


if __name__=='__main__':
    unittest.main()

