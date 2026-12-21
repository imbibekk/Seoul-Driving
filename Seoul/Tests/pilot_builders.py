"""Small, offline regression tests for the street evidence builders.

Run with the data-build Python environment. The LP test uses scipy.
"""
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import zlib

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pilot_publish import staged
from pilot_gate_records import bar_methods, verify_ink


class Coverage(unittest.TestCase):
    def test_archive_rejects_replacement_and_outside_is_selective(self):
        from pilot_client import RouteArchive, district_key
        from pilot_coverage import coverage, select
        exterior=dict(type='bus',district='',line='')
        centre=dict(exterior,district='종로구')
        region=district_key('outside')
        self.assertTrue(region)
        self.assertTrue(select(exterior,'',region,''))
        self.assertFalse(select(centre,'',region,''))
        with TemporaryDirectory() as folder:
            root=Path(folder)
            data=root/'Reference/Pilot'
            data.mkdir(parents=True)
            (data.parent/'Footways').mkdir()
            (root/'Content/Metro').mkdir(parents=True)
            path=data/'Drives.csv'
            path.write_text('original')
            with patch('pilot_client.DATA',data),patch('pilot_client.ROOT',root):
                obj=RouteArchive(SimpleNamespace(items=[exterior]))
                obj.verified=True
                obj.coverage_rows=[{'traffic_attempts':'2'}]
                other=path.with_suffix('.new')
                other.write_text('modified')
                other.replace(path)
                with self.assertRaisesRegex(ValueError,'evidence changed'):
                    coverage(obj)
                self.assertIsNone(obj.coverage_rows)

    def test_source_keys_and_mixed_drives(self):
        from pilot_coverage import coverage
        rows=[]
        for i,(code,line,n,clean) in enumerate((("rail-1","1호선",2,2),("rail-2","2호선",2,1),
                                               ("rail-3","3호선",0,0),("start-yonsei","",0,0))):
            rows.append(dict(index=str(i),id=code,type=code.split("-")[0],name="테스트",line=line,
                             district="종로구",outside="0",result="arrived" if i<3 else "local",
                             traffic_attempts=str(n),traffic_arrived=str(n),traffic_clean=str(clean),
                             start_gap_m=str(100*i),interventions="0"))
        obj=SimpleNamespace(verify=lambda:None,ensure_current=lambda:None,coverage_rows=None,places=SimpleNamespace(items=[dict(p)for p in rows]))
        with patch("pilot_coverage.rows",return_value=rows) as read:
            info=coverage(obj,group="rail",district="Jongno-gu")
            summary=info["counts"]
            self.assertEqual(summary["starts"],3)
            self.assertEqual(summary["distinct_names"],1)
            self.assertEqual(summary["traffic_tested"],2)
            self.assertEqual(summary["traffic_all_clean"],1)
            self.assertEqual(summary["traffic_missing"],1)
            self.assertEqual(summary["offset_over_150m"],1)
            self.assertEqual([r["id"] for r in info["review"]],["rail-2","rail-3"])
            self.assertEqual(coverage(obj,line="1호선")["counts"]["starts"],1)
            self.assertEqual(coverage(obj)["counts"]["traffic_missing"],1)
            self.assertIsNone(coverage(obj,line="9호선")["counts"]["median_offset_m"])
            read.assert_called_once_with("Drives.csv")
            self.assertEqual(obj.coverage_rows[1]['traffic_arrived'],'2')
            obj.coverage_rows=None
            for field in ("interventions","traffic_attempts","traffic_arrived","traffic_clean"):
                old=rows[1][field]
                for invalid in ("-1","","2.2",None):
                    rows[1][field]=invalid
                    with self.assertRaisesRegex(ValueError,field):
                        coverage(obj)
                    self.assertIsNone(obj.coverage_rows)
                rows[1][field]=old
            rows[1]["traffic_clean"]="3"
            with self.assertRaises(ValueError):
                coverage(obj)
            rows[1]["traffic_clean"]="1"
            rows[2]["id"]="rail-2"
            with self.assertRaises(ValueError):
                coverage(obj)


class Registration(unittest.TestCase):
    def setUp(self):
        d = TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.root = Path(d.name)
        self.ref = self.root/'Reference/Pilot'
        self.city = self.root/'Content/Metro'
        self.ref.mkdir(parents=True)
        self.city.mkdir(parents=True)
        (self.ref/'taken').write_bytes(b'original')
        (self.ref/'context').write_bytes(b'evidence')
        (self.city/'packet').write_bytes(b'base')

    def publish(self,fail=False):
        with staged(self.ref,self.city,['taken','fresh'],['packet'],['context']) as (ref,city):
            (ref/'taken').write_bytes(b'new')
            (ref/'fresh').write_bytes(b'delta')
            (city/'packet').write_bytes(b'update')
            # A builder may accidentally rewrite a dependency in its scratch
            # tree. Its changes must never reach the real source table.
            (ref/'context').write_bytes(b'changed')
            self.assertEqual((self.ref/'context').read_bytes(),b'evidence')
            if fail:
                raise ValueError('rejected by checker')

    def unaffected(self):
        self.assertEqual((self.ref/'taken').read_bytes(),b'original')
        self.assertFalse((self.ref/'fresh').exists())
        self.assertEqual((self.city/'packet').read_bytes(),b'base')
        self.assertEqual((self.ref/'context').read_bytes(),b'evidence')
        self.assertFalse(list(self.root.glob('.road-*')))

    def test_rollback(self):
        replace = os.replace
        def fail_last(src,dst):
            if dst == self.city/'packet':
                raise OSError('injected write failure')
            return replace(src,dst)
        with patch('pilot_publish.os.replace',side_effect=fail_last):
            with self.assertRaisesRegex(OSError,'injected'):
                self.publish()
        self.unaffected()

    def test_validation(self):
        with self.assertRaisesRegex(ValueError,'rejected'):
            self.publish(True)
        self.unaffected()
        self.publish()
        self.assertEqual((self.ref/'taken').read_bytes(),b'new')
        self.assertEqual((self.ref/'fresh').read_bytes(),b'delta')
        self.assertEqual((self.city/'packet').read_bytes(),b'update')
        self.assertEqual((self.ref/'context').read_bytes(),b'evidence')

    def test_paint(self):
        (self.ref/'CurrentLines.csv').write_text('kind,shape,status\n4,7,consistent\n')
        (self.ref.parent/'Field').mkdir()
        folder=self.city/'Field/Streets'
        folder.mkdir(parents=True)
        raw=struct.pack('<4i',0x4d524b32,0,0,1)+struct.pack('<ii6f4B',0,7,
                    14684.1606,12.,14685.,15.,0.,0.,4,0,0,0)
        packet=b'0000'+zlib.compress(raw)
        (folder/'tile').write_bytes(packet)
        (self.ref.parent/'Field/Streets.json').write_text(json.dumps(
             {'tiles':{'tile':hashlib.sha256(packet).hexdigest()}}))
        match=dict(mark=7,endpoints=[[14684.161,12.],[14685.,15.]])
        doc=dict(confirmed=1,additional=[dict(paint_match=match)])
        verify_ink(doc,self.ref,self.city)
        match['endpoints'][0][0] += .005
        with self.assertRaisesRegex(ValueError,'Missing stop line'):
            verify_ink(doc,self.ref,self.city)
        match['mark']=17
        with self.assertRaisesRegex(ValueError,'Unconfirmed stripe'):
            verify_ink(doc,self.ref,self.city)

    def test_survey_precision(self):
        from pilot_gate_records import tile_matches
        for sign in (1,-1):
            self.assertTrue(tile_matches(sign*35000.002,sign*35000.00390625))
            self.assertTrue(tile_matches(sign*35000.0024,sign*35000.))
            self.assertFalse(tile_matches(sign*35000.004,sign*35000.))
            self.assertFalse(tile_matches(sign*35000.004,float('inf')))

    def test_continued_lane(self):
        import numpy as np
        from pilot_gate_wide import confirmation
        candidate=dict(upstream_edge=0,axis=[30.,4.],bearing=[1.,0.],
                       continuation_m=6.,length=30.,setback_m=19.)
        paint={12:[(567,np.array([[17.,2.],[17.,7.]]))]}
        match,conflict=confirmation(candidate,paint,[{'way':12}])
        self.assertFalse(conflict)
        self.assertEqual((match['mark'],match['metres'],match['hit']),(567,19.,[17.,4.]))
        candidate['continuation_m']=0.
        self.assertEqual(confirmation(candidate,paint,[{'way':12}]),(None,True))

    def test_lane_ownership(self):
        from pilot_gate_wide import extend
        entry=dict(site=7,lanes=[3],setback_m=19.,lane_gap=1.,dot=1.,
                   span_m=0.,span_change=.1,skew=0.,register=.5,motions=['straight'])
        lines={k:dict(a058_row=k,signal=33) for k in (2,5)}
        for order in ((2,5),(5,2)):
            candidates={k:dict(entry,axis_gap=.15 if k==5 else .6) for k in order}
            chosen,dropped=extend({},candidates,None,lines,[])
            self.assertEqual(list(chosen),[5])
            self.assertEqual(dropped,{'competing_lane':1})

    def test_approach_width(self):
        import numpy as np
        from pilot_crossbars import sections
        # A crossing lies on a narrow link 15 m before the signal.
        # The last 9 m widen slightly. The game measures the terminal arm.
        nodes=dict(p=np.array([[0.,0.],[21.,0.],[30.,0.]]),signal=np.array([-1,-1,2]))
        edges=np.array([(0,1,0,9.,33,2),(1,2,0,9.8,33,2)],
                       dtype=[('a','i4'),('b','i4'),('flags','i4'),('width','f4'),('way','i4'),('lanes','i4')])
        pin=dict(register='example',match='both',signal='2',source='registered',width=4.,
                 length=9.,east=15.,south=0.,dx=0.,dy=1.)
        with patch('pilot_crossbars.rows',return_value=[pin]):
            matches,_=sections(nodes,edges)
        self.assertEqual(matches[1]['crossing_edge'],0)
        self.assertEqual(matches[1]['upstream_edge'],0)
        self.assertEqual(matches[1]['baseline_m'],7.998)
        self.assertEqual(matches[1]['setback_m'],20.)

    def test_deferred_crosswalk(self):
        from pilot_crossbar_records import encode
        item=dict(edge=7,record=3,signal=8,node=0,osm_way=2147483648,upstream_edge=4,
                  crossing_edge=6,skew=.1,baseline_m=9.,setback_m=21.,crossing_m=15.,
                  near_m=18.,east=3.12,south=12000.)
        doc=dict(holds=[item],base_count=17,edges=26)
        self.assertEqual(len(encode(doc)),48)
        for values in (dict(near_m=14.),dict(setback_m=11.),dict(skew=.25),
                       dict(upstream_edge=27),dict(east=float('nan'))):
            with self.assertRaises(ValueError):
                encode(dict(doc,holds=[dict(item,**values)]))
        with self.assertRaises(ValueError):
            encode(dict(doc,holds=[item,dict(item,edge=12)]))

    def test_paired_lane_pin(self):
        from pilot_gate_records import check_pair
        pair=dict(record=2,lane=22,opposing=[15.,9.],bearing=[1.,0.],spacing_m=3.,stagger_m=1.,
                  parallel=-.998,crossing_m=15.)
        r=dict(lanes=[21],points=[[16.,12.]],east=16.,south=15.,dot=.999,
               axis_gap=3.1,setback_m=23.,pin_pair=pair,
               extended=dict(register=3.,lane_gap=.5,motions=['straight','right']))
        check_pair(r)
        for changes in (dict(lane=21),dict(bearing=[0.,1.]),dict(spacing_m=5.1),dict(crossing_m=21.),
                        dict(parallel=-.89),dict(opposing=[19.,9.])):
            with self.assertRaises(ValueError):
                check_pair(dict(r,pin_pair=dict(pair,**changes)))

    def test_missing_evidence(self):
        from pilot_crossbar_records import verify
        (self.city/'PilotCrossbars.bin').write_bytes(b'index without a ledger')
        with self.assertRaisesRegex(ValueError,'CrosswalkHolds.json'):
            verify(self.ref)
        (self.ref/'CrosswalkHolds.json').write_text('{}')
        (self.city/'PilotCrossbars.bin').unlink()
        with self.assertRaisesRegex(ValueError,'PilotCrossbars.bin'):
            verify(self.ref)

    @patch('pilot_crossbar_records.verify',return_value={})
    def test_cross_street(self,_verify):
        (self.ref/'LaneEnds.json').write_text('{"additional":[]}')
        (self.ref/'StopLines.csv').write_text('edge,setback_m\n')
        ledger=self.ref/'BarMethods.csv'
        labels='edge,group,basic_m,queue_m,line_m,method,nominal_m,upstream,cross_right,cross_left,near_m\n'
        row='64,2,7,13.2,,cross street,13.2,64,22,29,10.4\n'
        ledger.write_text(labels+row)
        self.assertEqual(bar_methods(self.ref)[0][64]['cross_street']['left'],29)
        for error in ('64,22,29,8.4','64,22,22,10.4','64,64,29,10.4','64,22,29,nan'):
            ledger.write_text(labels+row.replace('64,22,29,10.4',error))
            with self.assertRaises(ValueError):
                bar_methods(self.ref)

    @patch('pilot_crossbar_records.verify',return_value={})
    def test_signal_method(self,_verify):
        (self.ref/'LaneEnds.json').write_text('{"additional":[]}')
        (self.ref/'StopLines.csv').write_text('edge,signal,setback_m,upstream_edge\n1,4,17.6,2\n')
        entry='edge,group,basic_m,queue_m,line_m,method,nominal_m,upstream\n1,4,9,9,17.6,paint,17.6,2\n'
        ledger=self.ref/'BarMethods.csv'
        ledger.write_text(entry)
        self.assertEqual(bar_methods(self.ref)[0][1]['group'],4)
        for error in (entry.replace('1,4','1,7'),entry.replace('17.6,paint','nan,paint'),
                      entry.replace('17.6,2','17.6,3'),entry.replace('paint','width'),
                      entry+'2,4,9,9,12,paint,12,2\n'):
            ledger.write_text(error)
            with self.assertRaises(ValueError):
                bar_methods(self.ref)

    def test_missing_curve_evidence(self):
        from pilot_curve_records import verified
        with self.assertRaisesRegex(ValueError,'Curves.json'):
            verified(self.ref)
        (self.ref/'Curves.json').write_text('{}')
        with self.assertRaisesRegex(ValueError,'PilotCurves.bin'):
            verified(self.ref)

    def test_split_one_way(self):
        # Jeongneung-ro, pre-fit edges 440574–76. Preserve both OSM IDs.
        import numpy as np
        from pilot_separation import Crossings,key
        pts=np.array([[4000.,-3086.79],[3979.06,-3089.66],[3976.22,-3090.05],[3928.96,-3100.25]])
        ways=[518709400,518709400,538081760]
        arcs=np.array([(i,i+1,w,9.6,50./3.6,28,3)for i,w in enumerate(ways)],
                      dtype=[('a',int),('b',int),('way',int),('width',float),('speed',float),('flags',int),('lanes',int)])
        probe=Crossings.__new__(Crossings)
        probe.A=SimpleNamespace(arcs=arcs,pts=pts,inc=[[],[0],[1],[2]],out=[[0],[1],[2],[]],
                                nodes=[{'signal':-1}for _ in pts])
        probe.require=self.assertTrue
        probe.tiles={(w,key(pts[i],pts[i+1])):[w] for i,w in enumerate(ways)}
        probe.roads=SimpleNamespace(replaced=set(),regraded=set(),reserved=set(),
                                    lines=[SimpleNamespace(length=np.linalg.norm(b-a))for a,b in zip(pts,pts[1:])])
        probe.extend_names=False
        probe.labels={k:('정릉로','primary')for k in ways}
        self.assertEqual(probe.groups(1,False)[0],[[0],[1]])
        probe.extend_names=True
        self.assertEqual(probe.groups(1,False),([[0],[1],[2]],ways))
        self.assertEqual(probe.groups(2,False),([[0],[1],[2]],ways))
        for field,bad in [('speed',10.),('lanes',2),('width',7.),('flags',20)]:
            old=arcs[field][2]
            arcs[field][2]=bad
            self.assertEqual(probe.groups(1,False)[0],[[0],[1]])
            arcs[field][2]=old
        probe.A.nodes[2]['signal']=0
        self.assertEqual(probe.groups(1,False)[0],[[0],[1]])
        probe.A.nodes[2]['signal']=-1
        probe.labels[ways[-1]]=('다른길','primary')
        self.assertEqual(probe.groups(1,False)[0],[[0],[1]])

    def test_deck_quantization(self):
        import numpy as np
        from pilot_layers import engine_profile
        mesh=SimpleNamespace(e={'a':np.array([0,1,2]),'b':np.array([1,2,3])},
                             z=np.array([8.,9.,10.,11.]))
        indices,rendered=engine_profile(mesh,mesh.z+[1.e-10,0.,1.2,0.])
        self.assertEqual(indices.tolist(),[2])
        self.assertEqual(mesh.affected.tolist(),[1,2])
        self.assertEqual(rendered[2],float(np.float32(11.2)))


if __name__=='__main__':
    unittest.main()

