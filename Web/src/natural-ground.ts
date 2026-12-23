import {lyingSnowGLSL} from './lying-snow';
import * as T from 'three';
import {worldStyle} from './world-style';
// Seoul is ringed by granite mountains (Bukhansan, Bugaksan, Inwangsan, Namsan, Gwanaksan) whose cover is
// a mix of evergreen pine and deciduous oak, broken by bare granite on steep faces. The mapped
// forest/park colours of the ground textures are re-shaded here with world-space noise, slope-driven rock
// and a seasonal palette for the current month in Seoul.
type Season={pine:string;broad:string;grass:string;rock:string};
const SEASONS:Record<'winter'|'spring'|'summer'|'autumn',Season>={
 winter:{pine:'#33402c',broad:'#6e6152',grass:'#9a8a62',rock:'#9b968c'},
 spring:{pine:'#384a2f',broad:'#6f8f4a',grass:'#7f9a55',rock:'#a19c92'},
 summer:{pine:'#2f4329',broad:'#40602f',grass:'#6d8a45',rock:'#9a958b'},
 autumn:{pine:'#34452d',broad:'#9a6a34',grass:'#8e8a58',rock:'#a09a8f'},
};
export function seasonFor(month:number){return month===12||month<=2?'winter':month<=5?'spring':month<=8?'summer':'autumn';}
export const groundSeason={snow:{value:0},pine:{value:new T.Color()},broad:{value:new T.Color()},grass:{value:new T.Color()},rock:{value:new T.Color()}};
export function setSeason(month:number){const s=SEASONS[seasonFor(month)];groundSeason.pine.value.set(s.pine);groundSeason.broad.value.set(s.broad);groundSeason.grass.value.set(s.grass);groundSeason.rock.value.set(s.rock);}
setSeason(new Date(Date.now()+9*3600000).getUTCMonth()+1);

export const NATURAL_GROUND_HEAD=lyingSnowGLSL+`uniform vec3 uPine,uBroad,uGrass,uRock;uniform float uSnow,uNgNight;float ngNightWater=0.;vec3 ngGlints=vec3(0.);
float ngHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float ngNoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(ngHash(i),ngHash(i+vec2(1,0)),f.x),mix(ngHash(i+vec2(0,1)),ngHash(i+vec2(1,1)),f.x),f.y);}
float ngFbm(vec2 p){float v=0.,a=.5;for(int i=0;i<4;i++){v+=a*ngNoise(p);p=p*2.03+vec2(17.3,9.1);a*=.5;}return v;}`;
/** Fragment code; expects linear diffuseColor, a view-space \`normal\`, and the given world-position expression. */
/** \`distant\` treats every mapped green area as woodland: beyond the street tiles, Seoul's green is its mountains. */
export function naturalGroundBody(world:string,distant=false){return `{
 vec3 ngUp=normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz);
 float ngSlope=1.-clamp(dot(normalize(normal),ngUp),0.,1.);
 vec3 ngC=diffuseColor.rgb;float ngGreen=smoothstep(1.18,1.3,ngC.g/max(max(ngC.r,ngC.b),.001));
 // Mapped water is painted teal in the ground textures; detect it so it can be shaded as river rather than ground.
 float ngWater=smoothstep(.12,.2,ngC.b-ngC.r)*step(ngC.g,ngC.b*1.15);
 float ngForest=${distant?'ngGreen':'ngGreen*(1.-smoothstep(.27,.34,ngC.g))'};
 float ngGrass=ngGreen-ngForest;
 float ngWild=max(ngForest,smoothstep(.1,.22,ngSlope)*smoothstep(18.,45.,${world}.y)*smoothstep(.2,.35,dot(ngC,vec3(.333))));
 vec2 ngP=${world}.xz;
 float ngA=ngFbm(ngP*.012),ngB=ngFbm(ngP*.11+3.1),ngCanopy=ngNoise(ngP*.45);
 vec3 ngTree=mix(uPine,uBroad,smoothstep(.36,.7,ngA))*(.5+.8*ngB)*(.66+.55*ngCanopy);
 float ngRock=smoothstep(.05,.16,ngSlope)*smoothstep(.5,.68,ngFbm(ngP*.025+7.)+ngSlope*.6)*smoothstep(40.,110.,${world}.y);
 ngTree=mix(ngTree,uRock*(.78+.35*ngB),ngRock);
 // Turf is never one green: mown and worn patches, drier tips, clover, and blades that dissolve before they shimmer.
 float ngNear=1.-smoothstep(.12,.5,max(fwidth(ngP.x),fwidth(ngP.y))*4.),ngPatch=ngFbm(ngP*.07+21.),ngTuft=ngFbm(ngP*.9);
 vec3 ngLawn=mix(uGrass,vec3(dot(uGrass,vec3(.299,.587,.114)))*vec3(1.12,1.,.62),.3+.45*smoothstep(.42,.7,ngPatch));
 ngLawn*=(.5+.62*ngTuft+.2*ngPatch)*mix(1.,.72+.56*ngNoise(ngP*vec2(23.,17.)),ngNear);
 ngLawn=mix(ngLawn,ngLawn*vec3(.62,.8,.6),smoothstep(.56,.72,ngFbm(ngP*.31+4.))*.7);
 // Lawns take nearly all their colour from the season (the aerial photo is a summer image): straw-tan zoysia in winter.
 diffuseColor.rgb=mix(mix(ngC,ngLawn,ngGrass*.92),ngTree,ngWild);
 // Lying snow settles on level ground; forest canopy and steep granite stay patchy.
 float ngFlat=smoothstep(.8,.97,dot(normalize(normal),ngUp));
 vec4 ngSnow=uSnow>.001?snowOver(ngP,.45*(1.-ngWild),uSnow):vec4(0.);
 diffuseColor.rgb=mix(diffuseColor.rgb,ngSnow.rgb*(.94+.06*ngB),(1.-ngWater)*uSnow*ngFlat*mix(ngSnow.a,1.,ngWild)*mix(.85,.55+.35*ngCanopy,ngWild)*smoothstep(.15,.45,ngFbm(ngP*.05)+uSnow*.5));
 // The Han is a muted grey-green, silt-laden river: dark body colour, low roughness so the live sky and city reflect,
 // and wind ripples from two noise octaves perturbing the normal.
 if(ngWater>.01){vec2 ngQ=ngP*1.1;float ngE=.3;
  float ngH0=ngNoise(ngQ)+.5*ngNoise(ngQ*3.1+5.),ngHx=ngNoise(ngQ+vec2(ngE,0.))+.5*ngNoise((ngQ+vec2(ngE,0.))*3.1+5.),ngHz=ngNoise(ngQ+vec2(0.,ngE))+.5*ngNoise((ngQ+vec2(0.,ngE))*3.1+5.);
  vec3 ngRipple=(viewMatrix*vec4(ngH0-ngHx,0.,ngH0-ngHz,0.)).xyz;normal=normalize(normal+ngRipple*.22*ngWater);
  vec3 ngHan=vec3(.034,.05,.046)*(.85+.3*ngFbm(ngP*.003));diffuseColor.rgb=mix(diffuseColor.rgb,ngHan,ngWater);
  roughnessFactor=mix(roughnessFactor,.07,ngWater);
  // At night the Han is near-black; what you see is the city's lights glinting on the ripples in streaks that run toward the viewer, warm and cool.
  ngNightWater=ngWater*uNgNight;vec2 ngV=normalize(ngP-cameraPosition.xz+1e-3),ngS=vec2(dot(ngP,vec2(-ngV.y,ngV.x)),dot(ngP,ngV));float ngG=ngNoise(vec2(ngS.x*.55,ngS.y*.035))*(.55+.9*ngNoise(ngS*vec2(.3,1.6)+ngH0*2.));
  ngGlints=mix(vec3(1.,.72,.42),vec3(.8,.88,1.),step(.5,ngNoise(ngP*.07)))*smoothstep(.8,1.05,ngG)*.4*clamp(1.-fwidth(ngS.x*.55)*1.6,0.,1.)*ngNightWater;}
}`;}
export function addSeasonUniforms(shader:{uniforms:Record<string,T.IUniform>}){Object.assign(shader.uniforms,{uNgNight:worldStyle.night,uSnow:groundSeason.snow,uPine:groundSeason.pine,uBroad:groundSeason.broad,uGrass:groundSeason.grass,uRock:groundSeason.rock});}
/** Applied to a fragment shader that already contains naturalGroundBody: dims the water's sky reflection at night and adds the light glints. */
export const finishNaturalGround=(fs:string)=>fs.replace('#include <opaque_fragment>','outgoingLight=outgoingLight*(1.-.8*ngNightWater)+ngGlints;\n#include <opaque_fragment>');
