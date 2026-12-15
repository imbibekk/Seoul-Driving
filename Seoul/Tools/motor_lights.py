"""Movable player lights, median buses and traffic lamp material slots."""
lamps=[]
for i,car in enumerate(traffic):
 bus=car.name.startswith('Bus')
 driver=i==len(traffic)-1
 if driver or bus:
  for sign in [-1,1]:
   spot=bpy.data.lights.new('Low beam','SPOT')
   spot.color=(.82,.91,1.);spot.energy=72 if bus else 59
   spot.spot_size=math.radians(48);spot.spot_blend=.74;spot.shadow_soft_size=.114
   lamp=new('Low beam',spot);lamp.parent=car
   lamp.location=(5.43 if bus else 2.39,sign*(.85 if bus else .53),.72 if bus else .63)
   lamp.rotation_euler=Vector((1.,sign*.061,-.132)).to_track_quat('-Z','Y').to_euler()
 if motion and not driver:
  light=bpy.data.lights.new('Brake light','POINT')
  light.color=(1.,.025,.009);light.energy=0;light.shadow_soft_size=.24
  lamp=new('Brake light',light);lamp.parent=car
  lamp.location=(-5.55 if bus else -2.56,0.,.72)
  mat=mats['Rear' if bus else 'Diode']
  slot=next(slot for slot in car.material_slots if slot.material==mat)
  slot.link='OBJECT';slot.material=mat
  lamps.append((light,slot,mat))
signalSlots=[]
for group in ('StationSignals','PlazaSignals'):
 sceneObject=bpy.data.objects[group]
 slots=[]
 for kind in ['LensGreen','LensAmber','LensRed']:
  slot=next(sl for sl in sceneObject.material_slots if sl.material==mats[kind])
  slot.link='OBJECT';slot.material=mats[kind];slots.append(slot)
 signalSlots.append(slots)
def switch_lamps(rows):
 for row,(light,slot,rest) in zip(rows,lamps):
  braking=row[6]>.5
  light.energy=5.1 if braking else 0
  slot.material=mats['StopRed'] if braking else rest
 for phase,slots in zip(rows[0,3:5],signalSlots):
  for i,colour in enumerate(('PassGreen','SlowGold','StopRed')):
   slots[i].material=mats[colour if i==int(phase) else 'LightOff']
