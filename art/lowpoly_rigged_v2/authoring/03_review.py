# Presentation objects never enter character exports.
for o in npc_parts:
 if o['part_slot']=='weapon':
  o.vertex_groups.clear();vg=o.vertex_groups.new(name='hand.L' if o['part_index']!=1 else 'hand.R');vg.add(list(range(len(o.data.vertices))),1,'REPLACE')
DEFAULT_PARTS={'body':1,'head':1,'face':1,'hair':3,'torso':3,'legs':3,'feet':2,'headwear':0,'back':0,'weapon':0}
def npc_variant(parts=DEFAULT_PARTS):
 for o in npc_parts:
  on=parts.get(o['part_slot'],0)==o['part_index'];o.hide_set(not on);o.hide_render=not on
npc_variant()
for i,t in enumerate(targets):
 x=(-6,-2,2,6)[i%4];y=0 if i<4 else 5
 t['rig'].location=(x,y,0);t['review_location']=(x,y,0)
 t['rig'].animation_data.action=actions_by_id[t['id']]['Idle']
 # Disable dual-quaternion-only deformation so Blender matches glTF skinning.
 for o in t['meshes']:
  for mod in o.modifiers:
   if mod.type=='ARMATURE':mod.use_deform_preserve_volume=False
 def text(label,loc):
  d=bpy.data.curves.new('Label_'+label,'FONT');d.body=label;d.size=.25;d.align_x='CENTER';d.extrude=.002
  ob=bpy.data.objects.new('REVIEW_LABEL_'+label,d);stage.objects.link(ob);ob.location=loc;ob.rotation_euler=(math.radians(67),0,0)
  ob.data.materials.append(materials['White'])
 text(t['id'],(x,y-1.65,.02))
def area(name,loc,power,color,size):
 d=bpy.data.lights.new(name,'AREA');o=bpy.data.objects.new(name,d);stage.objects.link(o);o.location=loc;d.energy=power;d.color=color;d.shape='DISK';d.size=size;o.rotation_euler=(Vector((0,2,0))-o.location).to_track_quat('-Z','Y').to_euler()
area('KEY',(-7,-8,12),2100,(1,.83,.65),9)
area('FILL',(8,0,10),1600,(.68,.81,1),10)
area('RIM',(0,10,12),2500,(1,.71,.44),8)
bpy.ops.mesh.primitive_cube_add(size=1,location=(0,2,-.16));ground=bpy.context.object
for c in list(ground.users_collection):c.objects.unlink(ground)
stage.objects.link(ground);ground.name='REVIEW_Ground';ground.scale=(20,13,.3);ground.data.materials.append(materials['Ground'])
scene.world=bpy.data.worlds.new('RigReview_World');scene.world.use_nodes=True
bg=next(n for n in scene.world.node_tree.nodes if n.type=='BACKGROUND');bg.inputs['Color'].default_value=(.25,.31,.38,1);bg.inputs['Strength'].default_value=.5
def camera(name,loc,target,width):
 d=bpy.data.cameras.new(name);ob=bpy.data.objects.new(name,d);stage.objects.link(ob);ob.location=loc;ob.rotation_euler=(Vector(target)-ob.location).to_track_quat('-Z','Y').to_euler();d.type='ORTHO';d.ortho_scale=width;return ob
gallery_camera=camera('CAM_All_Creatures',(12,-22,17),(0,2,1),22)
detail_camera=camera('CAM_Motion',(5,-8,4),(0,0,1),6)
scene.camera=gallery_camera
scene.render.engine='CYCLES';scene.cycles.samples=24
scene.render.resolution_x=1500;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG';scene.view_settings.view_transform='AgX'
scene.frame_set(1);scene.render.filepath=os.path.join(OUT,'preview_creatures.png')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'SE_Rigged_Characters_v2.blend'))
bpy.ops.render.render(write_still=True)
print('Review gallery saved')
