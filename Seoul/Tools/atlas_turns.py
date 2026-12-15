"""Use only explicit lane and direction indications."""
import osmium,sys,json
from pathlib import Path
pbf,cache=map(Path,sys.argv[1:])
turns={}
for o in osmium.FileProcessor(str(pbf),osmium.osm.WAY).with_filter(osmium.filter.KeyFilter("turn:lanes","turn:lanes:forward","turn:lanes:backward","sidewalk","cycleway","bus:lanes","lanes:bus","surface","width","lanes","maxspeed")):
 if 'highway' not in o.tags:continue
 if not any(k in o.tags for k in ['turn:lanes','turn:lanes:forward','turn:lanes:backward','sidewalk','cycleway','bus:lanes','lanes:bus','lanes:bus:forward','bus:lanes:forward','bus:lanes:backward','busway']):continue
 turns[o.id]={k:v for k,v in o.tags if 'lanes' in k or k in ['busway','sidewalk','cycleway','oneway']}
(cache/'turns.json').write_text(json.dumps(turns))
