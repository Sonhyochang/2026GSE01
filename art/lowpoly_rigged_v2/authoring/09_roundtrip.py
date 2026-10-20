def bbox_for(objects,offset=Vector((0,0,0))):
 bpy.context.view_layer.update()
 dg=bpy.context.evaluated_depsgraph_get();points=[]
 for ob in objects:
  ev=ob.evaluated_get(dg);me=ev.to_mesh();points.extend(ob.matrix_world@v.co-offset for v in me.vertices);ev.to_mesh_clear()
 return [min(p[i] for p in points) for i in range(3)]+[max(p[i] for p in points) for i in range(3)]
roundtrip=[]
for sid,filename in [('NPC','NPC_Default_Rigged.glb'),('Tiger','MOB_Tiger_Rigged.glb'),('Hare','MOB_Hare_Rigged.glb')]:
 target=next(t for t in targets if t['id']==sid);rig=target['rig'];meshes=[o for o in target['meshes'] if not o.hide_render]
 original={}
 for clip in ['Walk','Run','Turn_L90','Jump']:
  rig.animation_data.action=actions_by_id[sid][clip]
  for fr in [1,8,17,23]:scene.frame_set(fr);original[(clip,fr)]=bbox_for(meshes,rig.location)
 rig.animation_data.action=actions_by_id[sid]['Idle'];scene.frame_set(1)
 tracked={name:set(getattr(bpy.data,name)) for name in ['objects','meshes','armatures','actions','materials']}
 tmp=bpy.data.scenes.new('TEMP_ROUNDTRIP');tmp.render.fps=30;bpy.context.window.scene=tmp
 bpy.ops.import_scene.gltf(filepath=os.path.join(OUT,'glb',filename))
 newactions=set(bpy.data.actions)-tracked['actions'];newrig=next(o for o in tmp.objects if o.type=='ARMATURE');newmeshes=[o for o in tmp.objects if o.type=='MESH']
 assert len(newactions)==12,(sid,'action count',len(newactions))
 assert len(newrig.data.bones)==len(rig.data.bones)
 maxerror=0
 for clip in ['Walk','Run','Turn_L90','Jump']:
  action=next(a for a in newactions if a.name.split('.')[0]==sid+'__'+clip)
  newrig.animation_data.use_nla=False;newrig.animation_data.action=action;newrig.animation_data.action_slot=action.slots[0]
  for fr in [1,8,17,23]:
   tmp.frame_set(round(action.frame_range[0])+fr-1);now=bbox_for(newmeshes)
   err=max(abs(a-b) for a,b in zip(original[(clip,fr)],now));maxerror=max(maxerror,err)
   if err>.005:print('ROUNDTRIP DETAIL',sid,clip,fr,'source',original[(clip,fr)],'imported',now,'range',list(action.frame_range))
 roundtrip.append({'rig_id':sid,'imported_clips':len(newactions),'sampled_clip_frames':16,'max_world_bbox_difference':maxerror})
 bpy.context.window.scene=scene
 for name in ['objects','actions','meshes','armatures','materials']:
  datablocks=getattr(bpy.data,name)
  for block in list(set(datablocks)-tracked[name]):datablocks.remove(block,do_unlink=True)
 bpy.data.scenes.remove(tmp)
 print('Roundtrip',roundtrip[-1])
report['glb_roundtrip']=roundtrip
report['glb_roundtrip_bboxes_within_0_005']=all(v['max_world_bbox_difference']<.005 for v in roundtrip)
write_json('validation_report.json',report)
