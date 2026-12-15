"""Refresh only the monument graph after changing flood.ush."""
from pathlib import Path
import unreal as ue
script=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'Tools/after_rain.py'
s=script.read_text()
exec(s[:s.index("graph('RainRoad')")]+s[s.index("graph('Floodlit')"):s.index("graph('BeaconGlass')")])
ue.log('MONUMENT_OK')
