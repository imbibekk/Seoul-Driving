"""Cross-check grade-separated roads against the MOLIT bridge inventory.

Run once after pilot_deck_directions.py. An inventory crossing is a link
to evidence, never a new road, an inferred route, or a measured clearance.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path

from pilot_records import load, rows, sha

URL = "https://www.data.go.kr/data/15081953/fileData.do"
SOURCE = "29176f7f29730cabcbc39969a11373b78846838f461b5a6f7a4ee62f8eba02af"
FILE = "NationalBridges.json"
# Reviewed against the mapped approach, the local aerial view and road
# inventory. Keyed by both OSM ways so a nearby approach cannot inherit it.
CHECKED = {
    (516368432,516368435): "증가로차도육교",
    (470803539,516643238): "청량차도육교",
    (1026934344,1209304202): "신내1교",
}


def extract(source):
    if sha(source) != SOURCE:
        raise ValueError("Review the new bridge register separately")
    with source.open(encoding="utf-8-sig",newline="") as stream:
        table = csv.reader(stream)
        head = next(table)
        if (head[0],head[10],head[17],head[31]) != ("교량명","교량시작점위도","교량높이","하부통과제한높이"):
            raise ValueError("Unrecognised bridge fields")
        for number,r in enumerate(table,2):
            if r[6] != "서울특별시":
                continue
            # These are record numbers, not spreadsheet physical lines.
            yield dict(row=number,name=r[0].strip(),district=r[7].strip(),gu=r[8],
                       road=r[3].strip(),lat1=float(r[10]),lon1=float(r[11]),
                       lat2=float(r[12]),lon2=float(r[13]),length_m=float(r[14]),
                       width_m=float(r[15]),sidewalk_m=float(r[16] or 0) or None,
                       structure_height_m=float(r[17]) or None,lanes=int(r[18]),
                       divided=r[19]=="Y",structure=r[20].strip(),year=int(r[21]) or None,
                       recorded_limit_m=float(r[31] or 0) or None)


def links(folder, records):
    from pilot_client import DEGREES_X, DEGREES_Y
    axes = {int(r["edge"]):(float(r["ux"]),float(r["uy"]))
            for r in rows(folder/"DeckDirections.csv")}
    grid = defaultdict(list)
    for r in records:
        ax,ay=(r["lon1"]-126.977)*DEGREES_X,(37.574-r["lat1"])*DEGREES_Y
        bx,by=(r["lon2"]-126.977)*DEGREES_X,(37.574-r["lat2"])*DEGREES_Y
        d=math.hypot(bx-ax,by-ay)
        # A point or a chord across a curved viaduct cannot locate a deck.
        if d<5 or not .70*r["length_m"]<=d<=1.28*r["length_m"]:
            continue
        key=((bx-ax)/d,(by-ay)/d,(ax+bx)/2,(ay+by)/2,d,r)
        pad=r["width_m"]*.5+6.
        for ix in range(int((min(ax,bx)-pad)//100),int((max(ax,bx)+pad)//100)+1):
            for iy in range(int((min(ay,by)-pad)//100),int((max(ay,by)+pad)//100)+1):
                grid[ix,iy].append(key)
    witnessed=set()
    for case in rows(folder/"Decks.csv"):
        i,j=int(case["upper"]),int(case["lower"])
        roads=int(case["bridge_way"]),int(case["lower_way"])
        x,y=float(case["east"]),float(case["south"])
        dx,dy=axes[i]
        if abs(math.hypot(dx,dy)-1)>.00001:
            raise ValueError("Bridge axis is not normalized")
        valid=[]
        for ux,uy,cx,cy,d,r in grid[int(x//100),int(y//100)]:
            longitudinal=abs((x-cx)*ux+(y-cy)*uy)
            lateral=abs((x-cx)*uy-(y-cy)*ux)
            parallel=abs(ux*dx+uy*dy)
            if parallel<.976 or longitudinal>d*.5+2. or lateral>r["width_m"]*.5+1.25:
                continue
            valid.append(dict(row=r["row"],name=r["name"],across_m=round(lateral,2),
                              along_m=round(longitudinal,2),cosine=round(parallel,5)))
        if not valid:
            continue
        checked=(roads in CHECKED and len(valid)==1 and valid[0]["name"]==CHECKED[roads])
        if checked:
            witnessed.add(roads)
        state="reviewed" if checked else ("candidate" if len(valid)==1 else "ambiguous")
        yield dict(upper=i,lower=j,status=state,candidates=valid)
    if witnessed!=set(CHECKED):
        raise ValueError("The reviewed bridge and lower road no longer agree")


def verify(folder,inputs=None):
    path=folder/FILE
    if inputs is not None and inputs.get("Reference/Pilot/"+FILE)!=sha(path):
        raise ValueError("Bridge inventory changed since the drive")
    doc=load(path)
    items=doc["records"]
    if (doc["sha256"]!=SOURCE or doc["url"]!=URL or doc["crossings"]!=sha(folder/"Decks.csv")
            or doc["directions"]!=sha(folder/"DeckDirections.csv") or len(items)!=596
            or len({item["gu"] for item in items})!=25 or len({r["row"] for r in items})!=len(items)
            or doc["matches"]!=list(links(folder,items))):
        raise ValueError("Invalid bridge register or spurious match")
    lookup={r["row"]:r for r in items}
    results={}
    for row in doc["matches"]:
        entries=[]
        for pin in row["candidates"]:
            r=lookup[pin["row"]]
            entries.append({**r, **pin})
        results[row["upper"],row["lower"]]=dict(status=row["status"],bridges=entries,url=URL)
    return results


def build(folder, source):
    records=list(extract(source))
    table=list(links(folder,records))
    doc=dict(url=URL,sha256=SOURCE,crossings=sha(folder/"Decks.csv"),
             directions=sha(folder/"DeckDirections.csv"),records=records,matches=table,
             note="Inventory height describes the structure. The separate restriction field is often missing. "
                  "Model separation is never a posted or surveyed vehicle limit.")
    path=folder/FILE
    tmp=path.with_suffix(".tmp")
    tmp.write_text(json.dumps(doc,ensure_ascii=False,allow_nan=False,separators=(",",":"))+"\n",encoding="utf-8")
    tmp.replace(path)
    results=verify(folder)
    from collections import Counter
    print(len(records),"Seoul inventory rows",len(results),"crossings",Counter(r["status"] for r in results.values()))


if __name__=="__main__":
    from pilot_rules import OUTPUT
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("--out",type=Path,default=OUTPUT)
    args=cli.parse_args()
    build(args.out,args.source)

