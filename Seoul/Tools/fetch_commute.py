"""Get the precise Seoul Open Data Plaza snapshots used by the compiled city."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

root=Path(__file__).resolve().parents[1]/'Reference/Streets'
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory',type=Path)
parser.add_argument('--check',action='store_true',help='Only validate files already downloaded')
args=parser.parse_args()
files=json.loads((root/'Boardings.json').read_bytes())['sources']
files['OA-15546-7.csv']=json.loads((root/'Masts.json').read_bytes())['source']
series={'OA-15067':1,'OA-12913':3,'OA-15546':3}
endpoint='https://datafile.seoul.go.kr/bigfile/iot/inf/nio_download.do?&useCache=false'
args.directory.mkdir(parents=True,exist_ok=True)
for name,digest in files.items():
    assert Path(name).name==name
    target=args.directory/name
    dataset,number=target.stem.rsplit('-',1)
    assert dataset in series and number.isdecimal()
    if not target.exists() and not args.check:
        print('Fetching',target.name,flush=True)
        body=f'infId={dataset}&seqNo=&seq={number}&infSeq={series[dataset]}'
        result=subprocess.run(['curl','-fsSL','--retry','2','--max-time','120','-d',body,endpoint],
                              stdout=subprocess.PIPE,check=True)
        if hashlib.sha256(result.stdout).hexdigest()!=digest:
            raise ValueError(f'Publication changed for {name}. Inspect the release before reimport.')
        with target.open('xb') as stream:
            stream.write(result.stdout)
    if hashlib.sha256(target.read_bytes()).hexdigest()!=digest:
        raise ValueError(f'Incorrect source {name}')
print('Verified',len(files),'Seoul source files')
