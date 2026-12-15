# Low-density city haze for the path-traced review pass. The UE level has
# a separate exponential-height fog component for interactive rendering.
bpy.ops.mesh.primitive_cube_add(size=2, location=(0,0,81))
volume=bpy.context.object;volume.name='Atmosphere';volume.scale=(420,440,160)
mat=bpy.data.materials.new('Mist');mat.use_nodes=True
nodes=mat.node_tree.nodes;links=mat.node_tree.links;nodes.clear()
out=nodes.new('ShaderNodeOutputMaterial');fog=nodes.new('ShaderNodeVolumeScatter')
fog.inputs['Density'].default_value=.0032
fog.inputs['Anisotropy'].default_value=.31
fog.inputs['Color'].default_value=(.52,.67,.92,1)
links.new(fog.outputs[0],out.inputs['Volume']);volume.data.materials.append(mat)
sc.cycles.volume_bounces=1
# Shift toward a cooler sky at the zenith.
t=w.node_tree;gradient=t.nodes.new('ShaderNodeTexGradient');gradient.gradient_type='LINEAR'
pos=t.nodes.new('ShaderNodeTexCoord');sep=t.nodes.new('ShaderNodeSeparateXYZ')
t.links.new(pos.outputs['Generated'],sep.inputs[0])
ramp=t.nodes.new('ShaderNodeValToRGB');cr=ramp.color_ramp
cr.elements[0].color=(.51,.37,.41,1)
cr.elements[1].color=(.021,.046,.126,1);cr.elements[1].position=.54
cr.elements.new(.164).color=(.149,.241,.473,1)
t.links.new(sep.outputs['Z'],ramp.inputs[0]);t.links.new(ramp.outputs[0],sky.inputs[0])
# Blender 5 compositor.
if 'plain' not in sys.argv:
 tree=bpy.data.node_groups.new('City optics','CompositorNodeTree')
 sc.compositing_node_group=tree
 tree.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
 rl=tree.nodes.new('CompositorNodeRLayers');gl=tree.nodes.new('CompositorNodeGlare')
 gl.inputs['Type'].default_value='Fog Glow';gl.inputs['Quality'].default_value='High'
 if gl.inputs.get('Threshold'):gl.inputs['Threshold'].default_value=1.1
 if gl.inputs.get('Strength'):gl.inputs['Strength'].default_value=.29
 if gl.inputs.get('Size'):gl.inputs['Size'].default_value=.34
 group=tree.nodes.new('NodeGroupOutput');tree.links.new(rl.outputs[0],gl.inputs[0]);tree.links.new(gl.outputs[0],group.inputs[0])
