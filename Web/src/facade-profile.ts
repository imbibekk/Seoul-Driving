import type {Building} from './city';
export type FacadeFamily='curtain'|'stone-office'|'civic'|'retail'|'brick'|'residential';
/** Seoul's post-1990 business districts (Teheran-ro, Gangnam-daero, Yeouido) are dominated by glass curtain-wall offices, so mid- and high-rise
 * offices default to curtain wall with some stone-clad variety. Mapped identities constrain use; façade geometry remains an architectural interpretation. */
const anchors:Record<string,{family:FacadeFamily;label:string}>={
 '223158436':{family:'civic',label:'세종문화회관'},'223158439':{family:'civic',label:'세종 체임버홀'},
 '141957171':{family:'civic',label:'대한민국역사박물관'},'196079106':{family:'civic',label:'주한미국대사관'},
 '141957172':{family:'stone-office',label:'교보생명'},'141957176':{family:'stone-office',label:'KT 광화문'},
 '233593617':{family:'stone-office',label:'한국프레스센터'},'332565592':{family:'curtain',label:'서울파이낸스센터'},
 '141779172':{family:'civic',label:'일민미술관'},'377289798':{family:'stone-office',label:'코리아나호텔'}
};
export function facadeProfile(b:Building){let seed=0;for(const c of String(b.id))seed=(seed*31+c.charCodeAt(0))>>>0;
 const anchor=anchors[String(b.id)],family:FacadeFamily=anchor?.family||(b.structure==='steel'&&b.height>30&&!['apartments','residential'].includes(b.type)?'curtain':(b.structure==='brick'||b.structure==='block')&&b.height<=20?'brick':['apartments','residential'].includes(b.type)?'residential':b.type==='house'||b.type==='detached'?'brick':b.height>95?'curtain':b.height>35&&['office','commercial','hotel'].includes(b.type)?(seed%4===0?'stone-office':'curtain'):b.height>50?(seed%3===0?'stone-office':'curtain'):b.height>35?(seed%3===0?'curtain':'stone-office'):['public','church'].includes(b.type)?'civic':seed%3===0&&b.height<=15?'brick':b.height>18&&seed%3===0?'stone-office':'retail');
 const profiles={curtain:{bay:2.7,window:.88,color:'#c7d0d1',floor:3.8},'stone-office':{bay:3.5,window:.52,color:['#d6d0c5','#b6bab9','#c5bba7'][seed%3],floor:3.6},civic:{bay:4.4,window:.4,color:'#d3cbb9',floor:4.1},retail:{bay:4.3,window:.69,color:['#c8c1b2','#b5afa4','#d8d1bd'][seed%3],floor:3.4},brick:{bay:3.2,window:.5,color:'#b7a08c',floor:3.2},residential:{bay:3.7,window:.64,color:'#d4d6ce',floor:3.0}};
 // Low-rise villas (다세대·연립, mapped as apartments or residential) are faced in red or brown brick and beige or grey ceramic
 // tile rather than the painted render of tower blocks; older ones more often brick.
 const villa=family==='residential'&&b.height<=18,y=b.year||0,pick=(seed>>4)%10;
 const villaFace=villa?(pick<(y&&y<2000?5:3)?{color:['#b46a52','#9c5a45','#8a6250'][pick%3],brick:true}:{color:['#d2c2a6','#c9c3b5','#b7a48c','#dcd8cc'][pick%4],brick:false}):undefined;
 // Seongsu-dong (성수동): former shoe and print factories and warehouses, now cafés and studios, plus new buildings under the
 // district's red-brick guideline (성동구 붉은벽돌 건축물 지원) — low and mid-rise buildings there read as red brick in photographs.
 if(!anchor&&inSeongsu(b)&&b.height<=30&&family!=='residential'){const red=['#a2523c','#93492f','#b0603f','#8c4a38'][seed%4];return {...profiles.brick,color:red,family:'brick' as FacadeFamily,brickFace:true,label:undefined,shops:true};}
 return {...profiles[family],...(villaFace?{color:villaFace.color}:{}),family,brickFace:villaFace?.brick??family==='brick',label:anchor?.label,shops:family==='retail'||family==='brick'};
}

/** Seongsu red-brick quarter: Seongsu-dong 1·2-ga between Ttukseom and Seongsu stations (local metres). */
export function inSeongsu(b:Building){const n=b.ring.length;if(!n)return false;let x=0,z=0;for(const p of b.ring){x+=p[0]/n;z+=p[1]/n;}return x>6300&&x<7700&&z>2700&&z<3700;}
