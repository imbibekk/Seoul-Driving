"""Build an offline review page for the sixty shared camera locations."""
from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
cameras=json.loads((root/'Reference/scene.json').read_text())['cameras']
names={'arrive271':'Route 271 · Yanghwa-ro','coach271':'Route 271 · Hongdae','door271':'Route 271 · Platform 14-016','tail271':'Route 271 · Rear view','music':'Headphones · Exit 9','wool':'Striped scarf · Market','satchel':'Backpack · Station guide','steelcar':'Fastback · Yanghwa-ro','scarlet':'Topline Tower · 148 Yanghwa-ro','tracks':'Adidas · Hongdae Brand Center','bend':'Curved glass · 148 Yanghwa-ro','mirror':'Yanghwa-ro · Driver approach','nineled':'NINE · 152 Yanghwa-ro','row152':'ABC-Mart and FOLDER · Exit 9','shoedoor':'Grand Stage · Entrance','avenue':'Station view · 152 Yanghwa-ro','alley':'Yanghwa-ro · Side street','passage':'Approaching the junction','turn16':'쌥이리 · World Cup buk-ro 2-gil','back':'Looking back to Yanghwa-ro','boutique':'Stand Oil · Entrance','leather':'Stand Oil · Display table','atrium':'Stand Oil · Media court','facet':'151 Yanghwa-ro · Façade','stripe':'E-Land · 153 Yanghwa-ro','sneakers':'Shoopen · Window displays','escalator':'Station connection · Mall side','directory':'Exit 9 · Neighborhood guide','commute':'Exit 9 · Evening pedestrians','ambassador':'Mercure · 144 Yanghwa-ro','lotte':'L7 · 141 Yanghwa-ro','hongik':'Hongik-ro · Eastbound','arcade':'Mercure · Hotel entrance','ginkgo':'Ginkgos · Exit 9 approach','zelkova':'Zelkovas · Fashion Street','grove':'Yanghwa-ro · Palace sidewalk','side':'Exit 9 · South sidewalk','duo':'Yanghwa-ro · Rooftop displays','bank':'151 Yanghwa-ro · Stand Oil','emporium':'156 Yanghwa-ro · Entrance','aisle':'Olive Young · Interior','portico':'LG Palace · Colonnade','lanes':'Yanghwa-ro · Exit 8 crossing','island':'Route 271 · Island approach','eight':'Exit 8 · Steps and canopy','eightSide':'Exit 8 · Yanghwa-ro corner','nine':'Hongik University Station · Exit 9','matching':'Exit 9 · Street approach','road':'Yanghwa-ro · Eastbound','chase':'Driver · Starting view','across':'LG Palace · 156 Yanghwa-ro','eland':'E-Land · 153 Yanghwa-ro','mirae':'Mirae Plaza · Exit 8','shelter':'Bus 271 · Hongdae median','heart':'Red Road · Café corner','booths':'Hongdae · Market stalls','walkway':'Fashion Street · Pedestrian square','site1':'Busking · Night Frames','stall':'Market · Bakery and records','vendor':'Market · Bunsik stand'}
data=[[name,names[key]] for key,(name,*_) in cameras.items()]
fast=[[cameras[key][0],names[key]] for key in json.loads((root/'Tools/review_set.json').read_text())]
page="""<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hongdae | Visual review</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101318;color:#faf9f5;font:15px/1.5 -apple-system,BlinkMacSystemFont,sans-serif}
main{width:min(1440px,95%);margin:1.8em auto}
header,footer,nav{display:flex;align-items:center;justify-content:space-between;gap:.8rem;flex-wrap:wrap}
small{color:#f3b554;font-weight:700;letter-spacing:.15em}
h1{font-size:clamp(22px,3vw,36px);line-height:1.25;margin:.3em 0}
select,button{color:inherit;background:#222831;border:1px solid #465363;border-radius:6px;font:inherit;padding:.48em .8em}
#quick[aria-pressed=true]{background:#eca655;color:#101318}
@media(max-width:590px){nav{display:grid;grid-template-columns:auto minmax(0,1fr) auto;width:100%}#quick{grid-column:1/-1}select{width:100%}}
select{max-width:65vw}button{cursor:pointer}button:hover{border-color:#f3b554}
figure{position:relative;margin:1.3em 0 .8em;aspect-ratio:16/9;background:#20252c;overflow:hidden}
figure img{position:absolute;inset:0;width:100%;height:100%;object-fit:contain}
b{position:absolute;top:1em;padding:.3em .65em;background:#101318df;font-size:.84em;border-radius:4px}
#left{left:1em}#right{right:1em}#edge{width:2px;background:white;position:absolute;height:100%}
input{width:100%;accent-color:#f3b554}footer,p{color:#b9c3d0}a{color:inherit}
</style>
<main>
<header><section><small>SEOUL AFTER DARK &nbsp; / &nbsp; 홍대</small><h1 id="title"></h1></section>
<nav><button id="quick" aria-pressed="false">Quick set · 8</button><button id="prev" aria-label="Previous camera">←</button><select id="camera" aria-label="Camera"></select><button id="next" aria-label="Next camera">→</button></nav></header>
<figure><img id="ref" alt="Blender Cycles preview"><img id="ue" alt="Unreal Editor capture" hidden>
<div id="edge" hidden></div><b id="left">Cycles</b><b id="right" hidden>Unreal Engine</b></figure>
<input type="range" min="0" max="100" value="50" aria-label="Comparison divider" id="split" hidden>
<footer><span id="status"></span><span>Map © <a href="https://www.openstreetmap.org/copyright">OpenStreetMap contributors</a></span></footer>
<p>After importing the map, run <code>bash Review.command --quick</code> and choose Quick set for eight views. Run <code>bash Review.command</code> for all 60. Reload after capture. Check the Exit 9 lettering, the wheel contact and the knit texture. Sky, reflections and exposure differ between renderers.</p>
</main>
<script>
const all=CAMERAS,fast=SHORTSET,id=x=>document.getElementById(x),pick=id('camera'),ue=id('ue'),split=id('split')
let short=false,shots=all
function populate(){
 pick.options.length=0
 shots=short?fast:all
 shots.forEach(([key,name],i)=>pick.add(new Option((i+1)+' / '+name,i)))
}
populate()
id('quick').onclick=()=>{
 short=!short
 id('quick').setAttribute('aria-pressed',String(short))
 id('quick').textContent=short?'Show all 60':'Quick set · 8'
 populate();show(0)
}
function compare(ready){
 for(const e of [ue,split,id('edge'),id('right')])e.hidden=!ready
 id('status').textContent=ready?'Drag to compare the two renders.':'Cycles reference only. No matching Unreal capture loaded.'
}
function wipe(){id('edge').style.left=split.value+'%';ue.style.clipPath='inset(0 0 0 '+split.value+'%)'}
function show(i){
 pick.selectedIndex=(i+shots.length)%shots.length
 const [name,title]=shots[pick.selectedIndex]
 id('title').textContent=title
 id('ref').src='Reference/Review/'+name+'.jpg'
 compare(false)
 ue.src='Saved/SeoulReview/'+(short?'Quick/':'')+'Review_'+name+'.png'
}
ue.onload=()=>compare(ue.naturalWidth===1920&&ue.naturalHeight===1080)
ue.onerror=()=>compare(false)
id('prev').onclick=()=>show(pick.selectedIndex-1)
id('next').onclick=()=>show(pick.selectedIndex+1)
pick.onchange=()=>show(pick.selectedIndex)
split.oninput=wipe
wipe();show(0)
</script></html>"""
(root/'Compare.html').write_text(page.replace('CAMERAS',json.dumps(data,ensure_ascii=False)).replace('SHORTSET',json.dumps(fast,ensure_ascii=False)))
