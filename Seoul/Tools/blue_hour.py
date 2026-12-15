"""Apply a reproducible Hongdae lighting pass to the current imported map."""
import unreal as ue,json
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
actors=ue.get_editor_subsystem(ue.EditorActorSubsystem)
editor=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert editor.get_editor_world().get_name()=='Hongdae'
by_label={a.get_actor_label():a for a in actors.get_all_level_actors()}
lights=json.loads((root/'Reference/scene.json').read_text())['lights']
# The low sun illuminates the upper stories. Cool the diffuse fill at street level.
sun=by_label['Dusk']
sun.set_actor_rotation(ue.Rotator(pitch=-17,yaw=-121,roll=0),False)
key=sun.get_component_by_class(ue.DirectionalLightComponent)
key.set_intensity(6.)
key.set_light_color(ue.LinearColor(.92,.93,1.,1.))
sky=by_label['Sky'].get_component_by_class(ue.SkyAtmosphereComponent)
sky.set_editor_property('sky_luminance_factor',ue.LinearColor(.55,.84,1.4,1.))
fill=by_label['Skylight'].get_component_by_class(ue.SkyLightComponent)
fill.set_intensity(2.35)
mist=by_label['Haze'].get_component_by_class(ue.ExponentialHeightFogComponent)
mist.set_fog_density(.055)
mist.set_fog_inscattering_color(ue.LinearColor(.16,.235,.38,1.))
mist.set_directional_inscattering_color(ue.LinearColor(.08,.11,.17,1.))
# Scale from measured scene positions and authored intensities, never compound on rerun.
for label,a in by_label.items():
 if label.startswith('StreetLight_'):
  x,y,z,power,*rest=lights[int(label.split('_')[-1])]
  strength=1.6 if -1.<x<12.2 and -.3<y<8.3 else 4.9
  if -32<x<-11 and -56<y<-40:strength=.85
  if 18<x<35 and 10<y<22:strength=.72
  if 130<x<150 and 0<y<8:strength=1.55
  a.get_component_by_class(ue.PointLightComponent).set_intensity(power*strength)
 elif label.startswith('Ceiling151_'):
  a.rect_light_component.set_intensity({'Ceiling151_Table':150.,'Ceiling151_Court':140.,'Ceiling151_Door':59.}[label])
 elif label.startswith('Canopy9_'):a.rect_light_component.set_intensity(76.)
 elif label.startswith('ShopLight_'):a.rect_light_component.set_intensity(lights[int(label.split('_')[-1])][3]*5.)
grade=by_label.get('Hongdae dusk')
if not grade:
 grade=actors.spawn_actor_from_class(ue.PostProcessVolume,ue.Vector(0,0,-800))
 grade.set_actor_label('Hongdae dusk')
grade.set_editor_property('unbound',True)
settings=grade.get_editor_property('settings')
for param,value in [('auto_exposure_bias',0.),('bloom_intensity',.28),('vignette_intensity',.24),('color_saturation',ue.Vector4(1.,1.,1.,.91))]:
 settings.set_editor_property('override_'+param,True)
 settings.set_editor_property(param,value)
grade.set_editor_property('settings',settings)
if not ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level():raise RuntimeError('Could not save lighting')
ue.log('SEOUL_LIGHTING_OK')
