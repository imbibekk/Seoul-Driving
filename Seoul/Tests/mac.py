"""Run the Mac launch scripts against simulated engine commands in an isolated folder.
This covers shell argument handling, logs and required outputs only.
"""
from pathlib import Path
from PIL import Image
import sys,tempfile,subprocess,shutil
if sys.platform!='darwin':
 print('Skipped macOS script harness')
 sys.exit(0)
root=Path(__file__).resolve().parents[1]
def script(path,body):
 path.parent.mkdir(parents=True,exist_ok=True)
 path.write_text('#!/bin/bash\nset -eu\n'+body)
 path.chmod(0o755)
with tempfile.TemporaryDirectory(prefix='Hongdae app checks ') as temp:
 t=Path(temp)
 project=t/'Hongdae 5'
 project.mkdir()
 for name in ['Prepare','Review','VerifyPlay','VerifyCity','BuildMac','Play']:shutil.copy(root/(name+'.command'),project)
 (project/'Seoul.uproject').write_text('{}')
 (project/'Tools').mkdir()
 for name in ['inspect_frames.m','check_frames.sh']:shutil.copy(root/'Tools'/name,project/'Tools')
 home=t/'Epic Games/UE_5.7'
 batch=home/'Engine/Build/BatchFiles'
 def run(code,entry,*args):
  r=subprocess.run(['bash',entry+'.command',*args],cwd=project,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  assert r.returncode==code,(entry,r.returncode,code,r.stdout)
  return r.stdout
 run(2,'Review',home,'--quick')
 run(2,'BuildMac',home)
 run(2,'VerifyPlay','--app','No bundle')
 script(batch/'Mac/Build.sh','test "$1 $2 $3" = "SeoulEditor Mac Development"\ntest "$4" = "-Project=$PWD/Seoul.uproject"')
 script(home/'Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor',r"""
test "$1" = "$PWD/Seoul.uproject"
if [[ "$2" == /Engine/Maps/Entry ]]; then
 test "$3" = "-ExecutePythonScript=$PWD/Tools/bake.py"
 mkdir -p Content/Seoul
 echo stub > Content/Seoul/Hongdae.umap
 echo SEOUL_BAKE_OK > Saved/Logs/HongdaeImport.log
elif [[ "$3" == "-ExecutePythonScript=$PWD/Tests/editor.py" ]]; then
 echo SEOUL_MAP_OK > Saved/Logs/SeoulCheck.log
elif [[ "$3" == "-ExecCmds=py __import__('runpy').run_path(__import__('os').environ['SEOUL_REVIEW_SCRIPT'])" ]]; then
 test "$SEOUL_REVIEW_SCRIPT" = "$PWD/Tools/review.py"
 echo "Quick $SEOUL_QUICK_REVIEW"
 if [[ "$SEOUL_EXIT_REVIEW" == 1 ]]; then
  for arg in "$@"; do
   case "$arg" in -abslog=*) echo SEOUL_REVIEW_FINISHED > "${arg#-abslog=}";; esac
  done
 fi
elif [[ "$2" == /Game/Seoul/City && "$3" == -game ]]; then
 test -s Content/Seoul/Hongdae.umap
 echo Playing
else
 exit 79
fi
""")
 assert 'Playing' in run(0,'Play',home)
 # The first simulated package has no application. It must not pass.
 script(batch/'RunUAT.sh','exit 0')
 archive=t/'Output folder'
 run(3,'BuildMac',home/'Engine',archive)
 assert 'Quick 1' in run(0,'Review',home,'--quick')
 assert 'Quick 1' in run(0,'Review','--quick',home/'Engine')
 assert 'Quick 0' in run(0,'Review',home)
 assert 'SEOUL_REVIEW_FINISHED' in run(0,'Review',home,'--quick','--exit')
 run(2,'Review',home,'--unknown')
 app=t/'model.app'
 (app/'Contents/MacOS').mkdir(parents=True)
 import plistlib
 (app/'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'Seoul'}))
 script(app/'Contents/MacOS/Seoul',r"""
if [[ "$1" == -MetroReview ]]; then
 for ((i=0;i<33;i++)); do
  printf -v name 'City_%02d.png' "$i"
  echo capture > "$PWD/Review shots/$name"
  if [[ "$i" -lt 25 ]]; then echo "CITY_TRAVEL $i 3.1"; fi
 done
 echo "CITY_REVIEW_OK $PWD/Review shots"
 exit 0
fi
test "$1" = /Game/Seoul/Hongdae
[[ "$2" == -HongdaeReview || "$2" == -HongdaeRoute271 || "$2" == -HongdaeHotels || "$2" == -HongdaeExit9 || "$2" == -HongdaeLane ]]
for arg in "$@"; do
 case "$arg" in -abslog=*) log="${arg#-abslog=}";; esac
done
if [[ "$2" == -HongdaeRoute271 ]]; then
 echo "LogTemp: Display: SEOUL_ROUTE271_OK $PWD/Review shots" > "$log"
elif [[ "$2" == -HongdaeExit9 ]]; then
 echo "LogTemp: Display: SEOUL_EXIT9_OK $PWD/Review shots"
elif [[ "$2" == -HongdaeLane ]]; then
 echo "LogTemp: Display: SEOUL_LANE_OK $PWD/Review shots" > "$log"
elif [[ "$2" == -HongdaeHotels ]]; then
 echo "LogTemp: Display: SEOUL_HOTELS_OK $PWD/Review shots" > "$log"
else
 echo "LogTemp: Display: SEOUL_PLAY_OK $PWD/Review shots" > "$log"
fi
""")
 script(batch/'RunUAT.sh',r"""
test "$1" = BuildCookRun
test "$2" = "-project=$PWD/Seoul.uproject"
for arg in "$@"; do
 case "$arg" in -archivedirectory=*) dir="${arg#-archivedirectory=}";; esac
done
mkdir -p "$dir/Mac"
cp -R ../model.app "$dir/Mac/Seoul.app"
""")
 shots=project/'Review shots'
 shots.mkdir()
 for filename in ['Drive','Walk','Courier']:
  Image.new('RGB',(320,180)).save(shots/(filename+'.png'))
 run(1,'VerifyPlay','--app',app)
 Image.new('RGB',(320,180)).save(shots/'RedRoad.png')
 run(1,'VerifyPlay','--app',app)
 Image.new('RGB',(320,180)).save(shots/'Exit8.png')
 run(1,'VerifyPlay','--app',app)
 Image.new('RGB',(320,180)).save(shots/'PalaceShop.png')
 for name in ['YanghwaFirst','YanghwaNext','NineFirst','NineNext','NineLast','NineShops','NineDoor','TrackFirst','TrackNext','TrackLast','TrackShop','TrackCorner','FlagshipSalon','FlagshipCourt','ShoeWindow','MallLink','Ginkgo','Zelkova','PalaceWalk','HongikDrive','LotteCorner','MercureTower','MercureEntry','HotelWalk']:
  run(1,'VerifyPlay','--app',app)
  Image.new('RGB',(320,180)).save(shots/(name+'.png'))
 run(6,'VerifyPlay','--app',app)
 for index,f in enumerate(sorted(shots.glob('*.png'))):
  test=Image.new('RGB',(320,180))
  test.paste((174,198,236),(0,0,20+index*9,180))
  test.save(f)
 shutil.copy(shots/'Exit8.png',shots/'PalaceShop.png')
 run(7,'VerifyPlay','--app',app)
 wash=Image.new('RGB',(320,180),(253,252,251))
 wash.paste((185,156,132),(0,0,38,180))
 wash.save(shots/'PalaceShop.png')
 assert 'Overexposed view' in run(9,'VerifyPlay','--app',app)
 test=Image.new('RGB',(320,180))
 test.paste((64,80,95),(0,0,320,80))
 test.save(shots/'PalaceShop.png')
 # Others change while the panels remain dark. Require the panel test to fail.
 for key,x,y,w,h in [('Nine',66,22,32,23),('Track',83,26,14,18)]:
  for cue in ['First','Next','Last']:
   path=shots/(key+cue+'.png')
   with Image.open(path) as im:
    im.paste((110,110,110),(x*2,y*2,(x+w)*2,(y+h)*2))
    im.save(path)
 assert 'Check screen 152' in run(8,'VerifyPlay','--app',app)
 for key,x,y,w,h in [('Nine',66,22,32,23),('Track',83,26,14,18)]:
  for cue,rgb in zip(['First','Next','Last'],[(204,130,120),(115,182,182),(190,113,155)]):
   path=shots/(key+cue+'.png')
   with Image.open(path) as im:
    im.paste(rgb,(x*2,y*2,(x+w)*2,(y+h)*2))
    im.save(path)
 log=run(0,'BuildMac',home,archive)
 assert all('Panel '+n+' passed' in log for n in ['148','152'])
 assert 'Packaged game and route check finished' in log and 'RedRoad.png' in log and 'PalaceShop.png' in log and 'YanghwaNext.png' in log and 'PalaceWalk.png' in log and 'HotelWalk.png' in log
 assert 'FlagshipSalon.png' in log and 'FlagshipCourt.png' in log
 assert all(name+'.png' in log for name in ['NineFirst','NineNext','NineLast','NineShops','NineDoor','TrackFirst','TrackNext','TrackLast','TrackShop','TrackCorner'])
 assert 'MallLink.png' in log and 'ShoeWindow.png' in log
 assert len(list(archive.glob('*/Mac/Seoul.app')))==1
 run(4,'VerifyPlay','--hotels','--app',app)
 for frame in range(192):
  image=Image.new('RGB',(320,180))
  image.paste((144,162,230),(0,0,56+frame,180))
  image.save(shots/('Hotel_%04d.png'%frame))
 first=shots/'Hotel_0000.png'
 first_data=first.read_bytes()
 shutil.copy(shots/'Hotel_0001.png',first)
 run(7,'VerifyPlay','--hotels','--app',app)
 Image.new('RGB',(300,180)).save(first)
 run(4,'VerifyPlay','--hotels','--app',app)
 first.write_bytes(first_data)
 result=run(0,'VerifyPlay','--hotels','--app',app)
 assert 'Verified 192 hotel frames' in result
 if shutil.which('ffmpeg'):assert (shots/'Hongdae-Hotels-Unreal.mp4').stat().st_size>1024
 run(4,'VerifyPlay','--exit9','--app',app)
 for frame in range(96):
  shutil.copy(shots/('Hotel_%04d.png'%frame),shots/('Exit9_%04d.png'%frame))
 result=run(0,'VerifyPlay','--exit9','--app',app)
 assert 'Verified 96 station frames' in result
 if shutil.which('ffmpeg'):assert (shots/'Hongdae-Exit9-Unreal.mp4').stat().st_size>1024
 run(4,'VerifyPlay','--lane','--app',app)
 for frame in range(144):
  shutil.copy(shots/('Hotel_%04d.png'%frame),shots/('Lane_%04d.png'%frame))
 result=run(0,'VerifyPlay','--lane','--app',app)
 assert 'Verified 144 lane frames' in result
 if shutil.which('ffmpeg'):assert (shots/'Hongdae-Lane-Unreal.mp4').stat().st_size>1024
 run(4,'VerifyPlay','--route271','--app',app)
 for frame in range(144):
  shutil.copy(shots/('Hotel_%04d.png'%frame),shots/('Route271_%04d.png'%frame))
 result=run(0,'VerifyPlay','--route271','--app',app)
 assert 'Verified 144 bus frames' in result
 if shutil.which('ffmpeg'):assert (shots/'Hongdae-Route271-Unreal.mp4').stat().st_size>1024
print('Mac script simulation passed for missing tools, missing bundle, incomplete screenshots and paths with spaces')
