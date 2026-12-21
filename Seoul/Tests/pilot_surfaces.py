"""Offline checks for crossing evidence, profiles and vehicle observations."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest
from unittest.mock import patch
from types import SimpleNamespace
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
from pilot_records import load,rows,WHEEL_DATUM_M
from pilot_rules import METRO,OUTPUT
from pilot_deck_records import inspect
import pilot_surface_samples as samples
import pilot_bridge_register as bridge
from pilot_passages import cheongnyang_rack,require,Unresolved
from pilot_separation import insu_profile
from pilot_crossbars import reviewed_arms,CROSSINGS
from pilot_crossbar_records import REVIEWED,corroborated

# Original directed approaches, from the street atlas before driving.
ARMS={
370549 : (184595, 184596, 901451823, 20, 4, 13.8, (15869.6201171875, 993.3200073242188), (15861.0400390625, 958.0399780273438)),
370553 : (184597, 184596, 901451823, 20, 4, 13.8, (15854.5498046875, 943.260009765625), (15861.0400390625, 958.0399780273438)),
370555 : (184598, 184597, 901451823, 20, 4, 13.8, (15848.2099609375, 931.260009765625), (15854.5498046875, 943.260009765625)),
370584 : (184611, 184596, 1188315031, 16, 4, 13.8, (15877.6201171875, 948.739990234375), (15861.0400390625, 958.0399780273438)),
370586 : (184612, 184611, 1188315031, 16, 4, 13.8, (16000.0, 880.0700073242188), (15877.6201171875, 948.739990234375)),
57380 : (26737, 26364, 465439257, 0, 2, 5.76, (-14685.01953125, 1188.7099609375), (-14694.9296875, 1164.6700439453125)),
242311 : (118871, 118933, 393461234, 20, 2, 6.4, (-6378.169921875, 12389.009765625), (-6435.10009765625, 12386.0400390625)),
436995 : (217735, 217734, 379537218, 0, 2, 5.76, (3287.43994140625, -2993.179931640625), (3265.010009765625, -2985.300048828125)),
436997 : (217736, 217735, 379537218, 0, 2, 5.76, (3290.25, -2996.820068359375), (3287.43994140625, -2993.179931640625)),
436999 : (217737, 217736, 379537218, 0, 2, 5.76, (3291.449951171875, -3000.0), (3290.25, -2996.820068359375)),
439042 : (218834, 217737, 379537218, 0, 2, 5.76, (3306.239990234375, -3039.14990234375), (3291.449951171875, -3000.0)),
438003 : (218261, 217734, 635356834, 20, 4, 13.8, (3282.639892578125, -2969.840087890625), (3265.010009765625, -2985.300048828125)),
438005 : (218262, 218261, 635356834, 20, 4, 13.8, (3292.47998046875, -2964.719970703125), (3282.639892578125, -2969.840087890625)),
}


class Alignment(unittest.TestCase):
    def test_register(self):
        assigned=bridge.verify(OUTPUT)
        self.assertGreater(len(assigned),100)
        insu=(443634,446276)
        self.assertNotIn(insu,assigned)
        self.assertTrue(any(v["status"]=="ambiguous" for v in assigned.values()))
        reviewed={k:v["bridges"][0] for k,v in assigned.items() if v["status"]=="reviewed"}
        self.assertEqual({v["name"] for v in reviewed.values()},set(bridge.CHECKED.values()))
        self.assertEqual(reviewed[179419,181150]["structure_height_m"],10.)
        self.assertIsNone(reviewed[179419,181150]["recorded_limit_m"])
        # Neither the wrong signed document nor a renamed street is acceptable.
        with self.assertRaises(ValueError):
            bridge.verify(OUTPUT,{"Reference/Pilot/"+bridge.FILE:"stale"})
        records=load(OUTPUT/bridge.FILE)["records"]
        records=[r for r in records if r["name"]!="신내1교"]
        with self.assertRaisesRegex(ValueError,"reviewed bridge"):
            list(bridge.links(OUTPUT,records))

    def test_holds(self):
        index={k:j for j,k in enumerate(sorted({r[0] for r in ARMS.values()} | {r[1] for r in ARMS.values()}))}
        pts=np.zeros((len(index),2))
        signals=np.full(len(index),-1,dtype=int)
        edges={}
        for k,(a,b,way,flags,lanes,width,p,q) in ARMS.items():
            pts[index[a]]=p
            pts[index[b]]=q
            edges[k]=dict(a=index[a],b=index[b],way=way,width=width,lanes=lanes,flags=flags)
        for k,definition in REVIEWED.items():
            signals[edges[k]["b"]]=definition[4]
        nodes=np.zeros(len(index),dtype=[("p",float,2),("signal",int)])
        nodes['p'],nodes['signal']=pts,signals
        files={r["register"]:r for r in rows(CROSSINGS)}
        selected=reviewed_arms(nodes,edges,set())
        self.assertEqual({r["edge"]:r["setback_m"] for r in selected},{370549: 20.284, 370553: 18.445, 370584: 24.942, 57380: 12.718, 242311: 15.656, 436995: 33.987, 438003: 31.482})
        for item in selected:
            source=files[item["register"]]
            self.assertTrue(corroborated(item,source))
            self.assertFalse(corroborated(dict(item,approach=[]),source))
            self.assertFalse(corroborated(item,dict(source,signal="0")))
        self.assertEqual(reviewed_arms(nodes,edges,set(REVIEWED)),[])
        for edge in (370549,370553):
            self.assertAlmostEqual(edges[edge]['width'],13.8)
            edges[edge]['width']=6.4
            with self.assertRaisesRegex(ValueError,'Unexpected Dongnam-ro'):
                reviewed_arms(nodes,edges,set())
            edges[edge]['width']=13.8
        edges[436997]["flags"]=32
        with self.assertRaisesRegex(ValueError,"Changed upstream"):
            reviewed_arms(nodes,edges,set())

    def test_rack(self):
        raw=(METRO/'stations.bin').read_bytes()
        centre,start=cheongnyang_rack(raw)
        np.testing.assert_allclose(start,[6169.605,-1405.003],atol=.003)
        self.assertGreater(start[1],centre[1])
        for invalid in (b'',raw[1:],raw+b'x',b'xxxx'+raw[4:]):
            with self.assertRaises(ValueError):
                cheongnyang_rack(invalid)

    def test_insu(self):
        ends=np.array([126.6808,153.6808])
        s=np.sort(np.r_[np.linspace(0,209.69,81),ends])
        g=np.interp(s,[0,104.88,128.16,144.78,153.6808,186.31,209.69],[66.1917,59.37,56.18,53.7523,52.4445,47.51,43.7384])
        z,roof=insu_profile(s,g,ends,require)
        np.testing.assert_allclose(z[[0,-1]],g[[0,-1]],atol=.001)
        self.assertAlmostEqual(np.ptp(s[roof]),27.)
        self.assertLess(np.max(abs(np.diff(z)/np.diff(s))),.128)
        with self.assertRaises(Unresolved):
            insu_profile(s,g,ends+[0.,.2],require)
        with self.assertRaises(Unresolved):
            insu_profile(s,g-4.*roof,ends,require)


    def test_stadium(self):
        import struct
        data=(METRO/'PilotDecks.bin').read_bytes()
        magic,_,_,vertices,links,bindings=struct.unpack_from('<6I',data)
        self.assertEqual(magic,0x314b4450)
        self.assertEqual(len(data),24+20*(vertices+links+bindings))
        points={k:(x,y,z,u) for k,x,y,z,u in
                struct.iter_unpack('<i4f',data[24:24+20*vertices])}
        arcs={k:(a,b,w) for k,a,b,w in
              struct.iter_unpack('<iiiQ',data[24+20*vertices:24+20*(vertices+links)])}
        self.assertEqual(arcs[259072], (127326,127352,1250121673))
        self.assertEqual(arcs[259124], (127352,127326,1250121673))
        self.assertNotIn(259045,arcs)
        self.assertNotIn(127253,points)
        self.assertNotIn(127310,points)
        for k in (127326,127352):
            self.assertAlmostEqual(points[k][3]-points[k][2],6.10,places=2)
        # Ground at the joining intersection is not present in the deck
        # overlay. Read the packed road so the first gradient is checked too.
        import zlib
        ground=zlib.decompress((METRO/'lanes.bin').read_bytes()[4:])
        x,y,z=struct.unpack_from('<3f',ground,16+20*127253)
        points[127253]=(x,y,z,z)
        ends=[(a,b) for a,b,way in arcs.values() if way==1250121672]
        self.assertEqual(len(set(ends)),12)
        self.assertIn((127253,127331),ends)
        for a,b in ends:
            self.assertIn((b,a),ends)
            p,q=np.array(points[a]),np.array(points[b])
            self.assertLess(abs(p[3]-q[3])/np.linalg.norm(p[:2]-q[:2]),.0931)
        low=next(i for i in rows(OUTPUT/'Decks.csv') if int(i['upper'])==259072)
        self.assertEqual((low['lower'],low['status']),('259045','raised'))
        self.assertAlmostEqual(float(low['modeled_m']),6.1,places=2)


class DriveSamples(unittest.TestCase):
    def test_duplicate(self):
        from pilot_surface_records import publish
        from pilot_records import sha
        with TemporaryDirectory() as folder:
            path=Path(folder)
            for filename in ('Positions.json','Decks.csv','NationalBridges.json',
                             'DeckDirections.csv','BridgePairs.json'):
                (path/filename).write_text('fixture')
            (path/'Starts.csv').write_text('index,edge,links\n0,7,1\n')
            (path/'Evidence.csv').write_text('edge,next\n7,-1\n')
            pos=dict(partial=False,count=1,evidence=sha(path/'Evidence.csv'))
            pairs=[dict(upper=1,lower=7,lower_edges=[7],east=6.,south=9.)]
            obs=[0,1,7,7,6.,9.,6.1]
            self.assertEqual(publish(path,path,pairs,pos,[obs])['passes'],1)
            with self.assertRaisesRegex(ValueError,"Duplicate"):
                publish(path,path,pairs,pos,[obs,obs])

    def test_endpoints(self):
        # Include a terminal hit only once. Ignore the opposite extension
        # of the segment and parallel or stationary motion.
        a=np.array([[-2.,0.],[0.,0.],[-1.,3.],[0.,-2.],[1.,0.]])
        b=np.array([[0.,0.],[1.,0.],[1.,3.],[0.,1.],[1.,0.]])
        which,t,p=samples.intersections(a,b,np.array([0.,-1.]),np.array([0.,2.]))
        self.assertEqual(which.tolist(),[0])
        self.assertEqual(t.tolist(),[1.])
        self.assertEqual(p.tolist(),[[0.,0.]])

    def test_origin_boundary(self):
        # Never manufacture a crossing from two consecutive drives.
        # The first real pass starts one edge before the lower segment.
        data=np.zeros(5,dtype=[('index',int),('edge',int),('xy',float,2),('z',float)])
        data['index']=[0,1,1,1,1]
        data['edge']=[1,2,1,1,1]
        data['xy'][:,0]=[-1.,-1.,1.,-1.,1.]
        data['xy'][0,0]=1.
        data['xy'][3:,1]=9.
        data['z']=.5+WHEEL_DATUM_M
        roads=SimpleNamespace(x=np.array([[0.,-10.],[-2.,0.]]),
                              v=np.array([[0.,20.],[4.,0.]]),norm=np.array([[0.,.05],[.25,0.]]),
                              w=np.array([3.,1.]),predict=lambda i,p,h:(np.full(len(i),6.4),None))
        hit=samples.grouped(data,np.array([False,True,False]))
        with patch.object(samples,'land',return_value=0.):
            out=samples.measure(data,hit,dict(lower_edges=[1],upper=0,lower=1),roads)
        self.assertEqual(len(out),1)
        np.testing.assert_allclose(out[0],[1,0,1,1,0.,0.,5.9])
        data['edge'][0]=-1
        with self.assertRaises(ValueError):
            samples.grouped(data,np.array([False,True,False]))

    def test_observed(self):
        pair=dict(upper=1,upper_reverse=2,lower=3,lower_reverse=4,
                  upper_edges=[1,2],lower_edges=[3,4],east=0.,south=0.,model_m=6.1,needs_review=False)
        seen={(1,3):[dict(index=5,edge=4,east=0.,south=0.,model_m=4.8)]}
        def read(**args):
            return inspect([pair],passes=seen,observed_only=True,**args)['items']
        self.assertEqual(read(edge=3),[])
        self.assertEqual(read(index=0),[])
        self.assertEqual(read(index=5,edge=4,issues_only=True)[0]['observed_below']['passes'],1)
        self.assertEqual(read(index=5,edge=1),[])

    def test_partial(self):
        with TemporaryDirectory() as folder:
            p=Path(folder)
            (p/'Positions.json').write_text('{"partial":true}')
            with patch.object(samples,'signature',return_value={}):
                with self.assertRaisesRegex(ValueError,"Complete matching"):
                    samples.build(None,[],p)


if __name__=="__main__":
    unittest.main()

