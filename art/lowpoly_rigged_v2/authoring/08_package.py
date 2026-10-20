def write_json(name,data):
 with open(os.path.join(OUT,name),'w',encoding='utf8') as f:json.dump(data,f,ensure_ascii=False,indent=2)
for slot,idx in DEFAULT_PARTS.items():npc_rig[slot+'_index']=idx
npc_rig['default_parts']=json.dumps(DEFAULT_PARTS)
npc_rig['library_selection_required']=True
mob_catalog=[];part_catalog=[];rig_catalog=[]
for t in targets:
 rig=t['rig']
 rig_catalog.append({'rig_id':t['id'],'armature':rig.name,'bone_count':len(rig.data.bones),'bones':[{'name':b.name,'parent':b.parent.name if b.parent else None,'head':list(b.head_local),'tail':list(b.tail_local),'deform':b.use_deform} for b in rig.data.bones]})
 for o in t['meshes']:
  o.data.calc_loop_triangles();entry={'mesh':o.name,'rig_id':t['id'],'vertices':len(o.data.vertices),'triangles':len(o.data.loop_triangles),'materials':[m.name for m in o.data.materials]}
  if t['biped']:entry.update({'slot':o['part_slot'],'index':o['part_index'],'library':'glb/NPC_AllParts_Rigged.glb'});part_catalog.append(entry)
  else:
   entry.update({k:o[k] for k in ['mob_index','species_id','display_name','diet','danger']});entry['file']='glb/MOB_'+t['id']+'_Rigged.glb';mob_catalog.append(entry)
with open(os.path.join(BASE,'lowpoly_kit_v1','npc_appearance_presets.json'),encoding='utf8') as f:appearances=json.load(f)
appearances['kit_version']='2.0';appearances['rig_id']='NPC';appearances['source_snapshot']='v1 appearance assignments, not regenerated from changing game source'
write_json('npc_appearance_presets.json',appearances)
write_json('mob_catalog.json',{'schema_version':1,'kit_version':'2.0','mobs':mob_catalog})
write_json('rig_catalog.json',{'schema_version':1,'rigs':rig_catalog})
write_json('animation_catalog.json',{'schema_version':1,'fps':30,'blender_axes':{'up':'+Z','forward':'-Y'},'glb_axes':{'up':'+Y','forward':'+Z'},'clips':animation_specs,'root_motion_bone':'root','root_rest_is_not_identity':True,'root_delta':'current_root_matrix * inverse(root_matrix_at_clip_start); extract displacement once','loop_endpoint':'Last frame duplicates cycle pose with accumulated root displacement; avoid double playing the endpoint','direction_blending':{'stationary_samples_degrees':[-90,-45,0,45,90],'stationary_clips':['Turn_R90','Turn_R45','Idle','Turn_L45','Turn_L90'],'walking_samples_degrees':[-45,0,45],'walking_clips':['WalkTurn_R45','Walk','WalkTurn_L45'],'recommended_transition_seconds':[.12,.18],'phase_sync':'Use normalized cycle phase when blending walk/run, then respect per-foot contact; rotation quaternions use shortest-arc interpolation','runtime_blend_tree_implemented':False},'jump_events':{'takeoff_frame':9,'apex_frame':17,'land_frame':28,'recover_frame':37},'gait_design':{'NPC':'alternating biped stance with opposed arm swing','Tiger_Wolf_Boar_Bear_Deer_Goral_walk':'four separate footfall phases, broad support duty','Tiger_Wolf_Boar_Bear_Deer_Goral_run':'offset front/hind gallop with flight intervals','Hare':'paired front/hind short hop and faster bound; not an alternating human gait'}})
write_json('npc_parts_catalog.json',{'schema_version':1,'kit_version':'2.0','rig_id':'NPC','indices_unchanged_from_v1':True,'default_parts':DEFAULT_PARTS,'materials':old_catalog['materials'],'compatibility':old_catalog['compatibility'],'parts':part_catalog,'library_warning':'All 31 alternatives are intentionally exported at a common origin. Select exactly one part per required slot and 0/1 per optional slot; do not render all alternatives together.'})
write_json('export_manifest.json',{'schema_version':1,'exports':exported})
print('Metadata packed. Triangles by animal:',[(m['species_id'],m['triangles']) for m in mob_catalog])
