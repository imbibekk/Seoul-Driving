import {test} from 'node:test';
import assert from 'node:assert/strict';
import {solarPosition,sunDirection,atmosphere,describeWeather,dustGrade,seoulClock,seoulMonth,overrideConditions,clockAt,type Conditions} from '../src/live-seoul';
import {seasonFor} from '../src/natural-ground';
import {foliageTintFor,setFoliageSeason,autumnTint} from '../src/vegetation';

test('solar position over Seoul matches published sun angles',()=>{
 // Winter solstice noon: 90 − 37.57 − 23.44 ≈ 29°; summer solstice ≈ 75.9°; both due south near local noon (≈12:30 KST).
 const winter=solarPosition(new Date('2026-12-21T12:32:00+09:00')),summer=solarPosition(new Date('2026-06-21T12:37:00+09:00'));
 assert.ok(Math.abs(winter.altitude-29)<.6,String(winter.altitude));assert.ok(Math.abs(winter.azimuth-180)<3);
 assert.ok(Math.abs(summer.altitude-75.9)<.6,String(summer.altitude));
 // Sunrise/sunset on 5 Dec are ≈07:32/17:14 KST (KASI); the geometric sun is within a degree of the horizon then.
 for(const t of ['2026-12-05T07:32:00+09:00','2026-12-05T17:14:00+09:00'])assert.ok(Math.abs(solarPosition(new Date(t)).altitude+.8)<1.2);
 const morning=solarPosition(new Date('2026-12-05T09:00:00+09:00'));assert.ok(morning.azimuth>110&&morning.azimuth<150,'south-east in the morning');
 assert.ok(solarPosition(new Date('2026-12-05T01:00:00+09:00')).altitude<-60);
});
test('sun direction uses scene axes: +x east, −z north, +y up',()=>{
 const [x,y,z]=sunDirection(0,90);assert.ok(Math.abs(x-1)<1e-9&&Math.abs(y)<1e-9&&Math.abs(z)<1e-9);
 const s=sunDirection(30,180);assert.ok(s[2]>.8&&s[1]>.49&&s[1]<.51,'noon sun is to the south (+z)');
});
const base:Conditions={temperature:4,weatherCode:0,cloudCover:5,precipitation:0,visibility:24000,windSpeed:3,pm25:10,pm10:20,observed:''};
test('atmosphere responds to night, overcast, rain and fine dust',()=>{
 const day=atmosphere(30,base),night=atmosphere(-20,base),grey=atmosphere(30,{...base,weatherCode:3,cloudCover:100});
 assert.equal(day.night,false);assert.equal(night.night,true);assert.ok(night.sunIntensity<day.sunIntensity);
 assert.ok(grey.sunIntensity<day.sunIntensity*.4);assert.ok(grey.overcast>.9);
 const dusty=atmosphere(30,{...base,pm25:110}),wet=atmosphere(30,{...base,weatherCode:63,precipitation:3});
 assert.ok(dusty.fogFar<day.fogFar*.5,'fine dust shortens visibility');assert.ok(dusty.turbidity>day.turbidity);
 assert.ok(dusty.fogColor[0]>day.fogColor[0],'dust haze is warmer than a clear sky');
 assert.equal(wet.precipitation,'rain');assert.equal(wet.wetness,1);assert.equal(atmosphere(30,{...base,weatherCode:73}).precipitation,'snow');
 for(const a of [day,night,grey,dusty,wet,atmosphere(5,null)]){for(const v of [a.sunIntensity,a.ambient,a.fogNear,a.fogFar,a.exposure,...a.fogColor,...a.sunColor])assert.ok(Number.isFinite(v));assert.ok(a.fogNear<a.fogFar);}
});
test('weather codes and Korean fine-dust grades follow WMO and Ministry of Environment bands',()=>{
 assert.equal(describeWeather(0).ko,'맑음');assert.equal(describeWeather(75).precipitation,'snow');assert.equal(describeWeather(95).precipitation,'rain');assert.equal(describeWeather(999).en,'Clear');
 assert.equal(dustGrade(15)!.ko,'좋음');assert.equal(dustGrade(16)!.ko,'보통');assert.equal(dustGrade(36)!.ko,'나쁨');assert.equal(dustGrade(76)!.ko,'매우 나쁨');assert.equal(dustGrade(null),null);
});
test('Seoul clock, month and diagnostic overrides use KST',()=>{
 assert.equal(seoulClock(new Date('2026-12-04T16:05:00Z')),'01:05');assert.equal(seoulMonth(new Date('2026-12-31T16:00:00Z')),1);
 assert.equal(seoulClock(clockAt('13.5',new Date('2026-12-04T16:05:00Z'))),'13:30');assert.equal(clockAt('x',new Date(5)).getTime(),5);
 assert.equal(overrideConditions('snow',null)!.weatherCode,73);assert.equal(overrideConditions(null,base),base);assert.equal(overrideConditions('bogus',null),null);
});
test('ground and street-tree palettes follow Seoul seasons',()=>{
 assert.equal(seasonFor(12),'winter');assert.equal(seasonFor(1),'winter');assert.equal(seasonFor(4),'spring');assert.equal(seasonFor(7),'summer');assert.equal(seasonFor(11),'autumn');
 assert.notEqual(foliageTintFor(11),foliageTintFor(7),'autumn ginkgo differs from summer green');assert.notEqual(foliageTintFor(12),foliageTintFor(7));
});
import {snowDepthAt} from '../src/live-seoul';
test('lying snow follows the measured depth for the current hour, or falling snow below freezing',()=>{
 const hourly={time:['2026-12-05T00:00','2026-12-05T01:00'],snow_depth:[0,.05]};
 assert.equal(snowDepthAt(hourly,'2026-12-05T01:15'),.05);assert.equal(snowDepthAt(undefined,'x'),0);assert.equal(snowDepthAt({time:['a'],snow_depth:[null]},'a'),0);
 assert.equal(atmosphere(30,{...base,snowDepth:.05}).snowCover,1);assert.equal(atmosphere(30,base).snowCover,0);
 assert.ok(atmosphere(30,{...base,weatherCode:73,temperature:-1}).snowCover>0);assert.equal(atmosphere(30,{...base,weatherCode:73,temperature:4}).snowCover,0);
});
import {isLeafless} from '../src/vegetation';
test('deciduous street trees are bare from December until April leaf-out',()=>{
 for(const m of [12,1,2,3])assert.equal(isLeafless(m),true,String(m));for(const m of [4,5,7,10,11])assert.equal(isLeafless(m),false,String(m));
});
test('autumn colours by species: ginkgo gold, zelkova russet, pine stays green; none in summer or winter',()=>{
 setFoliageSeason(11);const [g,z,p]=[autumnTint(0)!,autumnTint(2)!,autumnTint(5)!];
 assert.ok(g[1]>.95&&g[2]<.8,'ginkgo yellow');assert.ok(z[1]<.65&&z[0]>.95,'zelkova russet-orange');assert.ok(p[1]>p[0],'pine green');
 setFoliageSeason(7);assert.equal(autumnTint(0),null);setFoliageSeason(1);assert.equal(autumnTint(2),null);
});
