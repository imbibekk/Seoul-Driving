"""Check player journey screenshots, acoustic output and mapped river anchors."""
from pathlib import Path
import json, re, sys, wave, struct, zlib, shutil, hashlib
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1]
video=Path(sys.argv[1]).read_text(errors='replace')
assert 'SKY_FAIL' not in video and 'Fatal error' not in video
assert 'BRIDGE 2378.8 panels 13437' in video and 'APPROACH 0 blocked' in video
captures=Path(re.search(r'SKY_OK 10 (.+)',video)[1].strip())
out=Path(sys.argv[2]) if len(sys.argv)>2 else root/'Saved'/'Skyline'
out.mkdir(parents=True,exist_ok=True)
han=(root/'Content/Metro/han.bin').read_bytes()
magic,left,top,step,nx,ny,points,marks=struct.unpack_from('<8i',han)
assert magic==0x48414e32
offset=32+8*points+4*marks
size,compressed=struct.unpack_from('<ii',han,offset)
water=zlib.decompress(han[offset+8:offset+8+compressed])
assert size==nx*ny==len(water)
for x,y in [(-3510,5050),(7771,5150)]:
    assert water[(x-left)//step+nx*((y-top)//step)]>0
frames=re.findall(r'SKY_FRAME (\d+) (\d+) ([\d.]+) ms',video)
assert len(frames)==10
report=[]
for i,(label,lights,ms) in enumerate(frames):
    assert i==int(label) and (int(lights)==0 if i<8 else int(lights)>400)
    if i==9: assert int(lights)==1000
    png=captures/f'Sky_{i:02d}.png'
    with Image.open(png) as im:
        assert im.size==(1440,810)
        rgb=np.asarray(im.convert('RGB'))
        assert rgb.std()>4 and rgb.max()>55,(i,rgb.std(),rgb.max())
    shutil.copyfile(png,out/png.name)
    data=png.with_suffix('.png.pcm').read_bytes()
    channels=np.frombuffer(data,dtype='<i2').astype(float).reshape(-1,2)
    assert channels.shape==(24000,2) and np.abs(channels).mean()>1 and np.mean(abs(channels)>=32767)<.001
    with wave.open(str(out/f'Sky_{i:02d}.wav'),'wb') as w:
        w.setnchannels(2);w.setsampwidth(2);w.setframerate(24000);w.writeframes(data)
    report.append(dict(frame=i,light_sprites=int(lights),test_mean_ms=float(ms),
                       audio_peak=int(abs(channels).max()),sha256=hashlib.sha256(png.read_bytes()).hexdigest()))
assert len({x['sha256'] for x in report})==10
(out/'Route.json').write_text(json.dumps(report,indent=2)+'\n')
print('SKYLINE_CHECKS_OK',out)
