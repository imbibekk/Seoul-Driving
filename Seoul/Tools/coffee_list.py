from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
src=root/'Source/Seoul/Private'
folder=root/'Reference/Cafes'
pool=json.loads((folder/'Candidates.json').read_bytes())
g=json.loads((root/'Reference/Metro/Shopfronts.json').read_bytes())['glyphs']
choose=[1,1,2,6,3,0,6,7,2,0,0,7,3,1,1,3,2,2,0,0,0,1,1,2,1]
rows=[];code=[]
for i,(choices,k) in enumerate(zip(pool,choose)):
 r=choices[k]
 x,y=r['tile'].split('_')
 args=[int(x),int(y),r['block'],r['sign'],r['edge'],i,*r['at'],*r['axis'],r['width']]
 code.append(' {'+', '.join(map(str,args))+',TEXT("'+r['label']+'")},')
 rows.append(dict(number=i+1,**r))
(folder/'Places.json').write_text(json.dumps(rows,indent=1,ensure_ascii=False)+'\n')
(src/'CoffeePlaces.inl').write_text('\n'.join(code)+'\n')
words=['메뉴','아메리카노','카페라떼','콜드브루','바닐라라떼','오늘의 커피','핸드드립','주문','반납','COFFEE','ESPRESSO','ROASTERS','OPEN','4000','4500','5000','5500','6000','서울','산책','ORDER','PICK UP','서울커피','휴식','KOREA','LATTE']
(src/'CoffeeLetters.inl').write_text(''.join(' {'+str(len(t))+',{'+','.join(str(g.index(m)) for m in t)+'}}, // '+t+'\n' for t in words))
print(' / '.join(r['label'] for r in rows))
