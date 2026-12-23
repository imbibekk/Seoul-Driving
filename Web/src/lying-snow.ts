/**
 * Snow on the ground of a living city: soft drifts where nobody goes, and grey, trampled paths with single footprints where people walk.
 * snowOver(world metres, how busy 0..1, cover 0..1) gives colour and opacity. Fine marks fade before they shimmer.
 */
export const lyingSnowGLSL=`
float lsHash(vec2 p){vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float lsNoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(lsHash(i),lsHash(i+vec2(1,0)),f.x),mix(lsHash(i+vec2(0,1)),lsHash(i+vec2(1,1)),f.x),f.y);}
float lsPrints(vec2 p,float share){
 vec2 g=p/.62,id=floor(g);float seed=lsHash(id+5.3);if(seed>share)return 0.;
 // Neighbouring steps head roughly the same way.
 float a=6.283*lsNoise(p*.045+17.)+.5*(lsHash(id+9.1)-.5),c=cos(a),s=sin(a);vec2 d=(fract(g)-.3-.4*vec2(lsHash(id+1.7),lsHash(id+2.9)))*.62;d=vec2(c*d.x+s*d.y,-s*d.x+c*d.y);
 float sole=1.-smoothstep(.75,1.1,length((d-vec2(.035,0.))/vec2(.095,.052))),heel=1.-smoothstep(.75,1.1,length((d+vec2(.095,0.))/vec2(.042,.038)));return max(sole,heel);}
vec4 snowOver(vec2 p,float busy,float cover){
 float px=max(length(dFdx(p)),length(dFdy(p))),near=1.-smoothstep(.02,.09,px),mid=1.-smoothstep(.12,.6,px);
 float path=(lsNoise(p*.09+3.)*.6+lsNoise(p*.31+11.)*.28+lsNoise(p*1.1)*.12),trod=smoothstep(.36,.78,path)*busy;
 float lump=mix(.5,lsNoise(p*1.7)*.6+lsNoise(p*4.3)*.4,mid),crumb=mix(.5,lsNoise(p*13.)*.6+lsNoise(p*29.)*.4,near);
 vec3 fresh=vec3(.85,.875,.92)*(.93+.05*lsNoise(p*.21)+.05*lump),packed=vec3(.60,.615,.64)*(.8+.25*lump+.18*crumb);
 vec3 c=mix(fresh,packed,trod*(.45+.45*lump));
 float mark=near*lsPrints(p,busy*(.16+.7*trod));c*=1.-.3*mark;
 // The most used parts are worn through to the wet ground beneath.
 float worn=smoothstep(.62,1.12,trod*(.42+.45*lump+.4*crumb));
 return vec4(c,smoothstep(.25,.6,path*.6+cover*.45)*(1.-.6*worn));}
`;
