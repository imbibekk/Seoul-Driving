"""Recreate trees.json with openpyxl from Seoul's published 2026 workbook.
Usage: python tree_extract.py path/to/trees2026.xlsx. Mapo sheet only."""
import sys,hashlib,json,openpyxl
from pathlib import Path
source=Path(sys.argv[1])
stamp=hashlib.sha256(source.read_bytes()).hexdigest()
if stamp!='a24e0f9d26d1d8a8b2f2cc0eb617f8266bc074b4842ae6c9618f2786636ee31c':
 raise ValueError('Workbook differs from the source. Check sheet names, layout and version before updating.')
sheet=openpyxl.load_workbook(source,read_only=True,data_only=True)['마포구']
trees=[]
for row,(district,street,species,_,__,lon,lat) in enumerate(sheet.iter_rows(min_row=4,values_only=True),4):
 if not lon or not lat:continue
 X=(float(lon)-126.9235)*88355+51.09
 Y=(37.5555-float(lat))*110990+59.90
 x,y=.730*X-.683*Y,.683*X+.730*Y
 if -350<x<335 and -230<y<400:trees.append([row,street,species,float(lon),float(lat)])
doc=dict(source='https://data.seoul.go.kr/dataList/OA-23040/S/1/datasetView.do',sha256=stamp,sheet=sheet.title,columns=['row','street','species','longitude','latitude'],trees=trees)
Path(__file__).with_name('trees.json').write_text(json.dumps(doc,ensure_ascii=False,indent=1))
print(len(trees),'Mapo rows')
