report={'rig_count':8,'animal_species_count':7,'npc_module_count':len(npc_parts),'clip_count':len(animation_specs),'fps':30,'weights':{},'cycles':{},'contact':{},'ground':{},'max_unreachable_target':reach_stats,'game_build_run':False}
for target in targets:
 rig=target['rig'];sid=target['id'];bad=[];maxinf=0
 for ob in target['meshes']:
  validnames={b.name for b in rig.data.bones if b.use_deform}
  for v in ob.data.vertices:
   weights_list=[g.weight for g in v.groups if ob.vertex_groups[g.group].name in validnames]
   maxinf=max(maxinf,len(weights_list))
   if not weights_list or abs(sum(weights_list)-1)>1e-4:bad.append([ob.name,v.index])
 report['weights'][sid]={'unweighted_or_unnormalized_vertices':len(bad),'maximum_influences':maxinf,'bone_count':len(rig.data.bones)}
 assert not bad,(sid,bad[:5])
 visible=[o for o in target['meshes'] if not o.hide_render]
 maxloop=0;maxcontact=0;maxslip=0;minz=1000
 for clip,action in actions_by_id[sid].items():
  rig.animation_data.action=action;rig.animation_data.use_nla=False
  start,end=map(int,action.frame_range)
  first={};last={}
  positions={};all_samples=contact_samples[(sid,clip)]
  expected={(s['frame'],s['foot']):Vector(s['point']) for s in all_samples}
  for fr in range(start,end+1):
   scene.frame_set(fr);bpy.context.view_layer.update()
   root=rig.pose.bones['root'].matrix.copy()
   assert all(math.isfinite(x) for row in root for x in row)
   if fr in [start,end]:
    result={b.name:root.inverted()@b.matrix for b in rig.pose.bones}
    if fr==start:first=result
    else:last=result
   for (sf,key),point in expected.items():
    if sf!=fr:continue
    footname='foot.'+key if target['biped'] else 'foot_'+key
    actual=rig.pose.bones[footname].head.copy()
    maxcontact=max(maxcontact,(actual-point).length)
    prev=positions.get(key)
    if prev and prev[0]==fr-1:maxslip=max(maxslip,(actual-prev[1]).length)
    positions[key]=(fr,actual)
   # Mesh penetration check every other keyed frame and all event endpoints.
   if fr%2==1 or fr in [9,17,28,end]:
    dg=bpy.context.evaluated_depsgraph_get()
    for ob in visible:
     ev=ob.evaluated_get(dg);mesh=ev.to_mesh()
     if mesh.vertices:minz=min(minz,min(v.co.z for v in mesh.vertices))
     ev.to_mesh_clear()
  if action['loop']:
   diff=max(abs(first[bn][i][j]-last[bn][i][j]) for bn in first for i in range(4) for j in range(4))
   maxloop=max(maxloop,diff)
  print('Checked',sid,clip)
 report['cycles'][sid]={'maximum_root_relative_matrix_seam':maxloop}
 report['contact'][sid]={'maximum_baked_foot_target_error':maxcontact,'maximum_stance_frame_displacement':maxslip}
 report['ground'][sid]={'minimum_sampled_visible_mesh_z':minz}
 rig.animation_data.action=actions_by_id[sid]['Idle']
scene.frame_set(1)
report['all_weights_valid']=all(v['unweighted_or_unnormalized_vertices']==0 for v in report['weights'].values())
report['all_loop_seams_below_0_001']=all(v['maximum_root_relative_matrix_seam']<.001 for v in report['cycles'].values())
report['all_baked_feet_within_0_001']=all(v['maximum_baked_foot_target_error']<.001 for v in report['contact'].values())
with open(os.path.join(OUT,'validation_report.json'),'w',encoding='utf8') as f:json.dump(report,f,ensure_ascii=False,indent=2)
print('VALIDATION SUMMARY',json.dumps(report,ensure_ascii=False))
