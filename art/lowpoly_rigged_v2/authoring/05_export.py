import io_scene_gltf2,struct
exported=[]
def load_glb_json(path):
 raw=open(path,'rb').read();magic,ver,total=struct.unpack_from('<III',raw)
 assert magic==0x46546C67 and ver==2 and total==len(raw)
 length,kind=struct.unpack_from('<II',raw,12);assert kind==0x4e4f534a
 return json.loads(raw[20:20+length]),raw
format_id=next(t[0] for t in io_scene_gltf2.get_format_items(None,bpy.context) if t[0]=='GLB')
modes=[e.identifier for e in bpy.ops.export_scene.gltf.get_rna_type().properties['export_animation_mode'].enum_items]
actions_mode=next(m for m in modes if m=='ACTIONS')
for target in targets:
 rig=target['rig'];ad=rig.animation_data
 for tr in list(ad.nla_tracks):ad.nla_tracks.remove(tr)
 for name,act in actions_by_id[target['id']].items():
  track=ad.nla_tracks.new();track.name=act.name
  strip=track.strips.new(act.name,1,act);strip.action_slot=act.slots[0]
  strip.blend_type='REPLACE';strip.extrapolation='NOTHING';track.mute=True
 ad.use_nla=False;ad.action=actions_by_id[target['id']]['Idle']
def export_character(target,filename,meshes=None):
 rig=target['rig'];sid=target['id'];meshes=meshes or target['meshes'];location=rig.location.copy()
 hidden=[(o,o.hide_get(),o.hide_render) for o in meshes]
 for o in meshes:o.hide_set(False);o.hide_render=False
 rig.location=(0,0,0);scene.frame_set(1)
 bpy.ops.object.select_all(action='DESELECT');rig.select_set(True)
 for o in meshes:o.select_set(True)
 bpy.context.view_layer.objects.active=rig
 path=os.path.join(OUT,'glb',filename)
 result=bpy.ops.export_scene.gltf(filepath=path,export_format=format_id,use_selection=True,export_extras=True,export_animations=True,export_animation_mode=actions_mode,export_anim_single_armature=False,export_force_sampling=True,export_frame_range=False,export_def_bones=False,export_skins=True,export_rest_position_armature=True)
 data,raw=load_glb_json(path)
 expected=set(a.name for a in actions_by_id[sid].values());actual=set(a['name'] for a in data.get('animations',[]))
 assert actual==expected,(filename,'animation mismatch',actual,expected)
 assert len(data.get('skins',[]))==1
 assert len(data['skins'][0]['joints'])==len(rig.data.bones)
 assert len(data['meshes'])==len(meshes)
 for mesh in data['meshes']:
  for p in mesh['primitives']:assert 'JOINTS_0' in p['attributes'] and 'WEIGHTS_0' in p['attributes']
 rig.location=location
 for o,h,r in hidden:o.hide_set(h);o.hide_render=r
 entry={'file':'glb/'+filename,'rig_id':sid,'bone_count':len(rig.data.bones),'mesh_count':len(meshes),'clips':sorted(actual),'bytes':len(raw)}
 exported.append(entry);print('EXPORTED',filename,len(actual),'clips',len(meshes),'meshes')
 return entry
print('Exporter ready')
