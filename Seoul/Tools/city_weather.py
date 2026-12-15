"""Add Unreal's atmospheric cloud layer to the city level once."""
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
world=editor.get_editor_world()
assert world.get_name()=='City'
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
if not any(isinstance(a,u.VolumetricCloud) for a in actors.get_all_level_actors()):
 cloud=actors.spawn_actor_from_class(u.VolumetricCloud,u.Vector(0,0,0))
 cloud.set_actor_label('High clouds over Seoul')
for a in actors.get_all_level_actors():
 if isinstance(a,u.ExponentialHeightFog):
  fog=a.get_component_by_class(u.ExponentialHeightFogComponent)
  fog.set_fog_density(.0165)
  fog.set_fog_inscattering_color(u.LinearColor(.23,.29,.37,1.))
 if isinstance(a,u.SkyLight):
  sky=a.get_component_by_class(u.SkyLightComponent)
  sky.set_intensity(2.6)
assert level.save_current_level()
u.log('CITY_WEATHER_OK')
