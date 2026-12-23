// Live Seoul atmosphere: the real sun for the current moment at Seoul City Hall, and the current
// weather / fine-dust reading from Open-Meteo (free, keyless, CORS-enabled). Only the fixed city
// coordinates below are ever sent; no user data leaves the browser. Every network failure falls back
// to the astronomical sun with clear-sky defaults, so the scene never depends on the request.
export const SEOUL={lat:37.5665,lon:126.978};

const rad=Math.PI/180;
/** NOAA solar-position approximation (±0.5° — ample for lighting). Azimuth is clockwise from north. */
export function solarPosition(date:Date,lat=SEOUL.lat,lon=SEOUL.lon){
 const jd=date.getTime()/86400000+2440587.5,t=(jd-2451545)/36525;
 const l0=(280.46646+t*(36000.76983+t*.0003032))%360,m=357.52911+t*(35999.05029-.0001537*t);
 const e=.016708634-t*(.000042037+.0000001267*t);
 const c=Math.sin(m*rad)*(1.914602-t*(.004817+.000014*t))+Math.sin(2*m*rad)*(.019993-.000101*t)+Math.sin(3*m*rad)*.000289;
 const omega=125.04-1934.136*t,lambda=l0+c-.00569-.00478*Math.sin(omega*rad);
 const eps0=23+(26+(21.448-t*(46.815+t*(.00059-t*.001813)))/60)/60,eps=eps0+.00256*Math.cos(omega*rad);
 const decl=Math.asin(Math.sin(eps*rad)*Math.sin(lambda*rad));
 const y=Math.tan(eps*rad/2)**2;
 const eqTime=4/rad*(y*Math.sin(2*l0*rad)-2*e*Math.sin(m*rad)+4*e*y*Math.sin(m*rad)*Math.cos(2*l0*rad)-.5*y*y*Math.sin(4*l0*rad)-1.25*e*e*Math.sin(2*m*rad));
 const utcMinutes=date.getUTCHours()*60+date.getUTCMinutes()+date.getUTCSeconds()/60;
 const trueSolar=((utcMinutes+eqTime+4*lon)%1440+1440)%1440,hourAngle=trueSolar/4<0?trueSolar/4+180:trueSolar/4-180;
 const cosZenith=Math.sin(lat*rad)*Math.sin(decl)+Math.cos(lat*rad)*Math.cos(decl)*Math.cos(hourAngle*rad);
 const zenith=Math.acos(Math.max(-1,Math.min(1,cosZenith)));
 const azimuth=(Math.atan2(Math.sin(hourAngle*rad),Math.cos(hourAngle*rad)*Math.sin(lat*rad)-Math.tan(decl)*Math.cos(lat*rad))/rad+180)%360;
 return {altitude:90-zenith/rad,azimuth};
}
/** Scene axes: +x east, +z south, +y up. */
export function sunDirection(altitude:number,azimuth:number):[number,number,number]{const a=altitude*rad,z=azimuth*rad;return [Math.sin(z)*Math.cos(a),Math.sin(a),-Math.cos(z)*Math.cos(a)];}

export type Conditions={snowDepth?:number;temperature:number;weatherCode:number;cloudCover:number;precipitation:number;visibility:number;windSpeed:number;pm25:number|null;pm10:number|null;observed:string};
export type Precipitation='none'|'rain'|'snow';
/** WMO weather interpretation codes, as returned by Open-Meteo. */
export function describeWeather(code:number):{en:string;ko:string;precipitation:Precipitation}{
 const table:[number[],string,string,Precipitation][]=[[[0],'Clear','맑음','none'],[[1],'Mostly clear','대체로 맑음','none'],[[2],'Partly cloudy','구름 조금','none'],[[3],'Overcast','흐림','none'],[[45,48],'Fog','안개','none'],[[51,53,55,56,57],'Drizzle','이슬비','rain'],[[61,63,65,66,67,80,81,82],'Rain','비','rain'],[[71,73,75,77,85,86],'Snow','눈','snow'],[[95,96,99],'Thunderstorm','뇌우','rain']];
 const hit=table.find(([codes])=>codes.includes(code));return hit?{en:hit[1],ko:hit[2],precipitation:hit[3]}:{en:'Clear','ko':'맑음',precipitation:'none'};
}
/** Korean Ministry of Environment PM2.5 bands (µg/m³). */
export function dustGrade(pm25:number|null){if(pm25==null)return null;return pm25<=15?{en:'Good',ko:'좋음'}:pm25<=35?{en:'Moderate',ko:'보통'}:pm25<=75?{en:'Bad',ko:'나쁨'}:{en:'Very bad',ko:'매우 나쁨'};}

const smooth=(a:number,b:number,x:number)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t);};
const mix=(a:number[],b:number[],t:number)=>a.map((v,i)=>v+(b[i]-v)*t);
const hex=(c:string)=>[1,3,5].map(i=>parseInt(c.slice(i,i+2),16)/255);
export type Atmosphere={snowCover:number;night:boolean;daylight:number;overcast:number;haze:number;skyZenith:number[];sunIntensity:number;sunColor:number[];ambient:number;fogColor:number[];fogNear:number;fogFar:number;exposure:number;turbidity:number;backgroundIntensity:number;environmentIntensity:number;wetness:number;precipitation:Precipitation;precipitationRate:number};
/** Maps the sun altitude and current conditions to the scene's lighting parameters. Pure and deterministic. */
export function atmosphere(altitude:number,c:Conditions|null):Atmosphere{
 const clouds=(c?.cloudCover??15)/100,weather=describeWeather(c?.weatherCode??0),pm=c?.pm25??12;
 const daylight=smooth(-6,12,altitude),low=1-smooth(0,28,altitude);
 const overcast=Math.max(clouds*clouds,weather.precipitation!=='none'?.85:0);
 const sunIntensity=Math.max(.14,3.9*smooth(-2,20,altitude)*(1-.78*overcast));
 const sunColor=daylight<.05?hex('#9db4ff'):mix(mix(hex('#fff4d8'),hex('#ffae66'),low*(1-overcast*.6)),hex('#e6eaee'),overcast*.85);
 // Fine dust and humidity give Seoul its characteristic yellow-grey horizon.
 const haze=smooth(10,90,pm),clearFog=hex('#b9cbd6'),dustFog=hex('#c8c2ae'),greyFog=hex('#a7adb1'),nightFog=hex('#1d2433'),duskFog=hex('#d6a682');
 let fog=mix(mix(clearFog,dustFog,haze),greyFog,overcast*.8);fog=mix(fog,duskFog,low*daylight*(1-overcast)*.7);// At night Seoul's sky glows from the city's lights, scattered more by fine dust.
 fog=mix(mix(nightFog,hex('#463b3a'),.35+.5*haze+.15*overcast),fog,daylight);
 const visibility=Math.max(600,c?.visibility??24000);
 const fogFar=Math.max(1800,Math.min(32000,visibility*1.1,36000/(1+pm/30)));
 // Rain and snow veil the skyline well before the reported visibility limit.
 const veil=weather.precipitation==='none'?1:1/(1+(weather.precipitation==='snow'?9:5)*(.35+Math.min(1,(c?.precipitation??.5)/3)));
 const wetness=weather.precipitation==='rain'?1:weather.precipitation==='snow'?.45:Math.min(1,(c?.precipitation??0)*2);
 const skyZenith=mix(mix(mix(hex('#4f86cc'),hex('#9fb0bd'),haze*.85),hex('#a2a8ad'),overcast),mix(hex('#121a28'),hex('#3b3134'),Math.min(.85,.25+.55*haze+.45*overcast)),1-daylight);// Night zenith: Seoul's skyglow — city light scattered by fine dust and cloud turns the sky a dull orange-grey, never black.
 // Lying snow: measured depth, or fresh accumulation while it snows below freezing.
 const snowCover=Math.min(1,Math.max((c?.snowDepth??0)/.04,weather.precipitation==='snow'&&(c?.temperature??5)<1?.45:0));
 return {snowCover,night:altitude<2,daylight,overcast,haze,skyZenith,sunIntensity,sunColor,ambient:.34+.66*daylight*(1-overcast*.7)+.18*overcast*daylight,fogColor:fog,fogNear:fogFar*veil*.18,fogFar:Math.max(1400,fogFar*veil),exposure:1.08-.2*daylight+.1*overcast*daylight,turbidity:Math.min(12,2.5+pm/12+overcast*4),backgroundIntensity:.07+.73*daylight*(1-overcast*.45),environmentIntensity:.16+.74*daylight*(1-overcast*.35),wetness,precipitation:weather.precipitation,precipitationRate:weather.precipitation==='none'?0:Math.max(.25,Math.min(1,(c?.precipitation??.5)/3))};
}

/** Current Seoul conditions, or null if offline / blocked. Two keyless requests with a short timeout. */
export async function fetchSeoulConditions(timeoutMs=6000):Promise<Conditions|null>{
 const ctrl=new AbortController(),timer=setTimeout(()=>ctrl.abort(),timeoutMs);
 const at=`latitude=${SEOUL.lat}&longitude=${SEOUL.lon}&timezone=Asia%2FSeoul`;
 try{
  const [w,a]=await Promise.all([
   fetch(`https://api.open-meteo.com/v1/forecast?${at}&current=temperature_2m,weather_code,cloud_cover,precipitation,visibility,wind_speed_10m&hourly=snow_depth&forecast_days=1`,{signal:ctrl.signal}).then(r=>r.ok?r.json():null),
   fetch(`https://air-quality-api.open-meteo.com/v1/air-quality?${at}&current=pm2_5,pm10`,{signal:ctrl.signal}).then(r=>r.ok?r.json():null).catch(()=>null)]);
  const cur=w?.current;if(!cur||!Number.isFinite(cur.temperature_2m))return null;
  const num=(v:unknown,f:number)=>typeof v==='number'&&Number.isFinite(v)?v:f;
  return {temperature:cur.temperature_2m,weatherCode:num(cur.weather_code,0),cloudCover:num(cur.cloud_cover,15),precipitation:num(cur.precipitation,0),visibility:num(cur.visibility,24000),windSpeed:num(cur.wind_speed_10m,0),pm25:typeof a?.current?.pm2_5==='number'?a.current.pm2_5:null,snowDepth:snowDepthAt(w?.hourly,String(cur.time||'')),pm10:typeof a?.current?.pm10==='number'?a.current.pm10:null,observed:String(cur.time||'')};
 }catch{return null;}finally{clearTimeout(timer);}
}
/** Snow depth (m) for the current hour from Open-Meteo's hourly series. */
export function snowDepthAt(hourly:{time?:string[];snow_depth?:(number|null)[]}|undefined,now:string){if(!hourly?.time||!hourly.snow_depth)return 0;const i=hourly.time.indexOf(now.slice(0,13)+':00');const v=hourly.snow_depth[i>=0?i:0];return typeof v==='number'&&Number.isFinite(v)?Math.max(0,v):0;}
/** Diagnostic overrides: ?weather=clear|cloudy|rain|snow|fog|dust and ?hour=0–24 (KST). */
export function overrideConditions(kind:string|null,base:Conditions|null):Conditions|null{
 const preset:Record<string,Partial<Conditions>>={clear:{weatherCode:0,cloudCover:5,precipitation:0,pm25:10},cloudy:{weatherCode:3,cloudCover:100,precipitation:0},rain:{weatherCode:63,cloudCover:100,precipitation:3,visibility:7000},snow:{weatherCode:73,cloudCover:100,precipitation:1.5,visibility:4000,temperature:-2,snowDepth:.06},fog:{weatherCode:45,cloudCover:90,visibility:1500},dust:{weatherCode:1,cloudCover:20,pm25:110,pm10:180,visibility:6000}};
 if(!kind||!preset[kind])return base;return {temperature:3,weatherCode:0,cloudCover:15,precipitation:0,visibility:24000,windSpeed:6,pm25:20,pm10:30,observed:'override',...base,...preset[kind]};}
export function clockAt(hour:string|null,now=new Date()){const h=Number(hour);if(hour==null||!Number.isFinite(h)||h<0||h>24)return now;const k=new Date(now.getTime()+9*3600000);k.setUTCHours(0,0,0,0);return new Date(k.getTime()-9*3600000+h*3600000);}
/** Seoul wall-clock time (KST, UTC+9, no daylight saving). */
export function seoulClock(date:Date){const k=new Date(date.getTime()+9*3600000);return `${String(k.getUTCHours()).padStart(2,'0')}:${String(k.getUTCMinutes()).padStart(2,'0')}`;}
/** Month in Seoul (1–12), used for seasonal vegetation. */
export function seoulMonth(date:Date){return new Date(date.getTime()+9*3600000).getUTCMonth()+1;}
