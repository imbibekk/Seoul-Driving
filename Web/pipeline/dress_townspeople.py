"""Textures for the Rocketbox townspeople: python3 dress_townspeople.py <rocketbox folder> <pose_townspeople output> <public/models/people>
person<i>.webp: body, head and hair on one sheet, hair edges in alpha. -normal: same layout. -cloth: red upper garment, green roughness, blue trousers."""
import json,sys
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
src,posed,out=map(Path,sys.argv[1:4]);W,H=2048,1024
BOX={'body':(0,0,1024,1024),'head':(1024,0,1024,640),'opacity':(1024,640,1024,384)}
# This face was painted far more orange than the rest of the library.
TONE={'Male_Adult_10':(179,125,86)}
lin=lambda c:(c/255.)**2.2
for f in sorted(posed.glob('person*.json'),key=lambda f:int(f.stem[6:])):
    i=int(f.stem[6:]);p=json.loads(f.read_text());folder,face=src/'av'/p['name'],src/'av'/p['head']
    def sheet(kind,mode,fill,size=(W,H)):
        s=Image.new(mode,(W,H),fill)
        for part,(x,y,w,h) in BOX.items():
            hit=list((folder if part=='body' else face).glob(f'*_{part}_{kind}.tga'))
            if hit:s.paste(Image.open(hit[0]).convert(mode).resize((w,h),Image.LANCZOS),(x,y))
        return s.resize(size,Image.LANCZOS)
    colour=sheet('color','RGBA',(90,70,60,255));alpha=np.array(colour)[:,:,3];alpha[:640]=255;alpha[:,:1024]=255
    rgb=np.array(colour.convert('RGB'))
    if p['head']!=p['name'] or p['head'] in TONE:
        # Hands and collarbones take the tone of the new face: both sheets' skin, measured on forehead-to-cheek and on the old face.
        def tone(f):
            t=np.array(Image.open(next(f.glob('*_head_color.tga'))).convert('RGB').resize((256,256))).astype(float).reshape(-1,3);r,g,b=t.T;s=(r>90)&(r-b>22)&(r-b<130)&(r>g)&(g>b*.95);return np.median(t[s],0)
        was,now=tone(folder),tone(face)
        if p['head'] in TONE:
            goal=np.array(TONE[p['head']],float);h=rgb[:640,1024:].astype(float);off=np.abs(h/np.maximum(h.sum(2,keepdims=True),1)-now/now.sum()).sum(2);k=np.clip((.24-off)/.12,0,1)*np.clip((h.max(2)/now.max()-.22)/.25,0,1)
            rgb[:640,1024:]=np.clip(h*(1+k[...,None]*(goal/now-1)),0,255).astype('u1');now=goal
        b=rgb[:,:1024].astype(float);near=np.abs(b/np.maximum(b.sum(2,keepdims=True),1)-was/was.sum()).sum(2);lit=b.max(2)/was.max()
        w=np.clip((.11-near)/.05,0,1)*np.clip((lit-.4)/.15,0,1)
        hand=Image.new('L',(W,H));pen=ImageDraw.Draw(hand);at=np.array(p['uv'])*[W,H]
        for t,k in zip(np.array(p['tri']).reshape(-1,3),p['part']):
            if k=='b-':pen.polygon([tuple(at[v]) for v in t],fill=255,outline=255)
        w*=np.array(hand.filter(ImageFilter.MaxFilter(5)))[:,:1024]/255.;rgb[:,:1024]=np.clip(b*(1+w[...,None]*(now/was-1)),0,255).astype('u1');print(i,'skin',was.round(),'to',now.round())
    colour=Image.fromarray(np.dstack([rgb,alpha]));colour.save(out/f'person{i}.webp',quality=82,alpha_quality=70,method=6)
    sheet('normal','RGB',(128,128,255),(1024,512)).save(out/f'person{i}-normal.webp',quality=80,method=6)
    uv=np.array(p['uv'])*[W,H];tri=np.array(p['tri']).reshape(-1,3)
    def cover(tag):
        m=Image.new('L',(W,H));d=ImageDraw.Draw(m)
        for t,k in zip(tri,p['part']):
            if k==tag:d.polygon([tuple(uv[v]) for v in t],fill=255,outline=255)
        return np.array(m.filter(ImageFilter.MaxFilter(5)))>0
    # Bones say roughly where each garment is; its own colour says where it ends, so hems, shirts and belts stay whole.
    soft=np.array(Image.fromarray(rgb).filter(ImageFilter.GaussianBlur(3))).astype(float);light=soft.max(2)
    feel=np.dstack([soft/np.maximum(soft.sum(2,keepdims=True),24)*3.2,np.log2(light+12)[...,None]*.55])
    thigh,calf=cover('bl'),cover('bc');zones=[cover('bu'),thigh|calf];mid=[np.median(feel[z],0) for z in zones];off=[np.abs(feel-m).sum(2) for m in mid];reach=[zones[0]|(thigh&~calf),zones[0]|zones[1]];masks=[]
    for k,tag in enumerate(('upper','lower')):
        m=reach[k]&(off[k]<off[1-k])&(off[k]<1.15)
        m=np.array(Image.fromarray((m*255).astype('u1')).filter(ImageFilter.MedianFilter(9)).filter(ImageFilter.GaussianBlur(1.2)))/255.;m*=reach[k]
        y=lin(rgb.astype(float))@[.3,.59,.11];masks.append(m);print(i,p['name'],tag,'mean',round(float(y[m>.5].mean()),4),'share of own zone',round(float((m>.5)[zones[k]].mean()),2),'of other',round(float((m>.5)[zones[1-k]].mean()),2))
    spec=np.array(sheet('specular','L',30)).astype(float);rough=np.clip(235-spec*.75,120,240)
    cloth=np.dstack([masks[0]*255.,rough,masks[1]*255.]).astype('u1');Image.fromarray(cloth).resize((1024,512),Image.LANCZOS).save(out/f'person{i}-cloth.webp',quality=84,method=6)
