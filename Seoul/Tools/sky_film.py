"""Resolve a SkyFilm log and its Unreal sample directory into a still or H.264 clip."""
from pathlib import Path
import re,subprocess,sys
from PIL import Image
import numpy as np
log=Path(sys.argv[1]).read_text(errors='replace')
match=re.search(r'FILM_SKY_OK (\d+) (\d+) (.+)',log)
if not match: raise SystemExit('Capture did not finish. See '+sys.argv[1])
frames,samples=map(int,match.groups()[:2])
source=Path(match[3].strip())
out=Path(sys.argv[2])
out.parent.mkdir(parents=True,exist_ok=True)
if len(list(source.glob('Sample_*.png')))!=frames*samples: raise SystemExit('Incomplete render')
ramp=np.arange(256,dtype='f')/255
decode=np.where(ramp<.04045,ramp/12.92,((ramp+.055)/1.055)**2.4)
t=np.arange(65536,dtype='f')/65535
encode=np.rint(255*np.where(t<.0031308,12.92*t,1.055*t**(1/2.4)-.055)).astype('u1')
def resolve(i):
    acc=None
    for j in range(samples):
        with Image.open(source/f'Sample_{i*samples+j:06}.png') as im:
            data=np.asarray(im.convert('RGB'))
            if acc is None: acc=np.zeros(data.shape,'f')
            acc+=decode[data]
    return encode[np.rint(acc*(65535./samples)).clip(0,65535).astype('uint16')]
first=resolve(0)
if first.std()<5:raise SystemExit('Black or blank frame')
if frames==1:
    Image.fromarray(first).save(out,format='PNG')
else:
    h,w=first.shape[:2]
    pcm=source/'Sky.pcm'
    assert pcm.stat().st_size==frames*4000
    command=['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s',f'{w}x{h}',
             '-r','24','-i','pipe:0','-f','s16le','-ar','24000','-ac','2','-i',str(pcm),
             '-c:v','libx264','-preset','fast','-crf','16','-pix_fmt','yuv420p',
             '-c:a','aac','-b:a','160k','-movflags','+faststart',str(out)]
    with subprocess.Popen(command,stdin=subprocess.PIPE) as p:
        for i in range(frames):p.stdin.write((resolve(i) if i else first).tobytes())
        p.stdin.close()
        if p.wait():raise SystemExit('Encoding error')
print('Resolved',frames,'frames at',samples,'samples',out)
