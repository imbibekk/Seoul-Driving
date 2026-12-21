"""Offline, synthetic payloads. This file never connects to a provider."""
from pathlib import Path
import sys,struct,unittest,json,tempfile
from unittest.mock import patch
from types import SimpleNamespace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
import seoul_live as live
NOW=live.parse_kst('2026-12-16 12:00:00')

class Feeds(unittest.TestCase):
    def test_district_budget(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(live,'allow',return_value=True):
            helper=live.Companion(Path(directory),{},checking=True)
            self.assertEqual(len(helper.test_sites),25)
            sent=[]
            pool=SimpleNamespace(submit=lambda function,kind,q:sent.append((kind,q[0])))
            for site in [0,*helper.test_sites,151,151,0]:
                for kind in live.BUDGET:
                    helper.submit(pool,kind,(site,0.,0.,88,1),8)
                    helper.active.clear()
                    helper.next_at.clear()
            self.assertEqual(len(sent),50)
            self.assertEqual(set(sent),{(k,i) for k in ('signals','address') for i in helper.test_sites})
    def test_clock(self):
        self.assertEqual(NOW,live.datetime(2026,12,16,3,tzinfo=live.timezone.utc).timestamp())
    def test_signals(self):
        row={'itstId':'33','trsmUtcTime':NOW*1000,'ntStsgStatNm':'protected-Movement-Allowed','ntStsgRmdrCs':'77',
             'etStsgStatNm':'stop-And-Remain','etStsgRmdrCs':100}
        def axes():return live.SAMPLE.unpack(live.signal([row],33,NOW))[3:11]
        self.assertEqual(axes(),(-1,0,-1,0,0,100,-1,0))
        row.update(stStsgStatNm=row['ntStsgStatNm'],stStsgRmdrCs=45)
        self.assertEqual(axes()[:2],(2,45))
        row.update(etStsgStatNm=row['ntStsgStatNm'])
        self.assertNotIn(2,axes()[::2])
        row.update(stStsgStatNm='stop-And-Remain',etStsgStatNm='stop-And-Remain')
        self.assertEqual(axes()[:2],(-1,0))
        row.update(stStsgStatNm=row['ntStsgStatNm'],stStsgRmdrCs=2)
        self.assertEqual(axes()[:2],(-1,0))
        for now,site in ((NOW-3,33),(NOW+13,33),(NOW,34)):
            self.assertIsNone(live.signal([row],site,now))
        self.assertIsNone(live.signal([row,row],33,NOW))
    def test_walk(self):
        row=dict(itstId='151',trsmUtcTime=int(NOW*1000),
                 ntPdsgStatNm='stop-And-Remain',ntPdsgRmdrCs=80,
                 stPdsgStatNm='permissive-Movement-Allowed',stPdsgRmdrCs=152,
                 wtPdsgStatNm='flashing',wtPdsgRmdrCs=110)
        def sample():return live.SAMPLE.unpack(live.signal([row],151,NOW))
        self.assertEqual(sample()[0],0x50485332)
        self.assertEqual(sample()[11:],(0,80,-1,0,-1,0,-1,0,2,152,-1,0,-1,0,-1,0))
        row.update(etStsgStatNm='protected-Movement-Allowed',etStsgRmdrCs=91)
        self.assertEqual(sample()[19:21],(1,152))
        row['stPdsgRmdrCs']=1
        self.assertEqual(sample()[19:21],(-1,0))
    def test_training(self):
        station={'subwayId':'1002','recptnDt':'2026-12-16 11:59:00','trainSttus':'3','statnNm':'홍대입구'}
        data={'realtimePositionList':[station]}
        self.assertIsNone(live.observation(data,3,False,NOW))
        self.assertIsNone(live.observation(data,2,False,NOW+31))
        result=live.observation(data,2,False,NOW,2)
        self.assertEqual(struct.unpack_from('<4iqii',result),(0x54524e32,2,1,2,NOW-60,3,12))
        self.assertEqual(result[32:].decode(),'홍대입구')
    def test_city(self):
        doc=b'''<SeoulRtd.citydata><CITYDATA><AREA_CD>POI088</AREA_CD>
        <LIVE_PPLTN_STTS><LIVE_PPLTN_STTS><PPLTN_TIME>2026-12-16 11:52</PPLTN_TIME>
        <AREA_CONGEST_LVL>BUSY</AREA_CONGEST_LVL><REPLACE_YN>N</REPLACE_YN></LIVE_PPLTN_STTS></LIVE_PPLTN_STTS>
        <ROAD_TRAFFIC_STTS><AVG_ROAD_DATA><ROAD_TRAFFIC_TIME>2026-12-16 11:53</ROAD_TRAFFIC_TIME></AVG_ROAD_DATA>
        <ROAD_TRAFFIC_STTS><LINK_ID>1000000111</LINK_ID><SPD>16.4</SPD></ROAD_TRAFFIC_STTS></ROAD_TRAFFIC_STTS>
        </CITYDATA></SeoulRtd.citydata>'''.replace(b'BUSY','붐빔'.encode())
        data=live.decode_city(doc)
        self.assertEqual(struct.unpack('<Iiqi',live.observation(data,88,True,NOW)),(0x43524431,88,NOW-480,3))
        self.assertEqual(struct.unpack('<IiqiqH',live.road_observation(data,88,NOW)),(0x53504432,88,NOW-420,1,1000000111,164))
        self.assertIsNone(live.observation(data,87,True,NOW))
        self.assertIsNone(live.observation(data,88,True,NOW+720))
        self.assertIsNone(live.road_observation(data,88,NOW+181))
        self.assertIsNone(live.road_observation(data,87,NOW))
        data['CITYDATA']['LIVE_PPLTN_STTS'][0]['REPLACE_YN']='Y'
        self.assertIsNone(live.observation(data,88,True,NOW))
        data['CITYDATA']['ROAD_TRAFFIC_STTS']['ROAD_TRAFFIC_STTS'].append({'LINK_ID':'1000000111','SPD':46})
        self.assertIsNone(live.road_observation(data,88,NOW))
        self.assertIsNone(live.decode_city(b'<!DOCTYPE a><a/>'))
    def test_addresses(self):
        glyphs='마포구 12'
        data={'response':{'status':'OK','result':[{'text':'서울특별시 마포구 12','type':'parcel'}]}}
        pkt=live.address(data,0.,1.,glyphs)
        self.assertEqual(struct.unpack_from('<Iffii',pkt),(0x41444431,0.,1.,0,6))
        data['response']['result'][0]['text']='부산광역시 마포구 12'
        self.assertIsNone(live.address(data,0.,1.,glyphs))
    def test_transport(self):
        with patch.object(live.subprocess,'run') as execute:
            execute.return_value=SimpleNamespace(returncode=1,stdout=b'')
            for url in ('http://swopenapi.seoul.go.kr','https://api.vworld.kr/req/address.ex','https://example.invalid/'):
                self.assertIsNone(live.get(url))
            execute.assert_not_called()
            self.assertIsNone(live.sample_trains('2'))
            execute.assert_not_called()
            self.assertIsNone(live.sample_trains(2))
            self.assertIn('/sample/json/realtimePosition/0/5/',execute.call_args[0][0][-1])
            self.assertEqual(set(execute.call_args.kwargs['env']),{'PATH'})
            self.assertIsNone(live.get(live.CROSS,dict(apikey='fixture-only')))
            self.assertNotIn('fixture-only',str(execute.call_args[0]))
            self.assertIn(b'fixture-only',execute.call_args.kwargs['input'])
    def test_credential_boundary(self):
        with tempfile.TemporaryDirectory() as directory,patch.dict(live.os.environ,{},clear=True):
            p=Path(directory)
            env=p/'private'
            env.write_text('export SEOUL_TDATA_API_KEY=fictional-unit-test\nIGNORE=never-use-this\n')
            self.assertEqual(live.credentials(env),{live.KEYS[0]:'fictional-unit-test'})
            self.assertTrue(live.allow(p,'signals'));self.assertFalse(live.allow(p,'signals'))
            self.assertNotIn('fictional',str(json.loads((p/'quota.json').read_bytes())))
            with patch.object(live,'get',return_value=None) as probe:
                helper=live.Companion(p,{live.KEYS[2]:'test-placeholder'})
                self.assertIsNone(helper.city('crowd',88,1))
                self.assertIsNone(helper.city('crowd',1,2))
                self.assertEqual(probe.call_count,1)
                self.assertNotIn('test-placeholder',str(probe.call_args))
if __name__=='__main__':unittest.main()
