from pathlib import Path
import json
root=Path(__file__).resolve().parents[1];folder=root/'Reference/Metro/Woodland'
candidates=json.loads((folder/'Paths.json').read_bytes())
choose={8:1}
paths=[options[choose.get(i,0)] for i,options in enumerate(candidates)]
(folder/'Selected.json').write_text(json.dumps(paths,ensure_ascii=False,indent=2)+'\n')
(root/'Source/Seoul/Private/MetroParkList.inl').write_text(''.join(' {P(%.4f,%.4f),%.9f},\n'%(*p['origin'],p['heading']) for p in paths))
