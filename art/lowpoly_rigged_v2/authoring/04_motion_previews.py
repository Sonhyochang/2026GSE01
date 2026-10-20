def motion_preview(clip):
 for t in targets:t['rig'].animation_data.action=actions_by_id[t['id']][clip]
 last=int(actions_by_id['NPC'][clip].frame_range[1])
 folder=os.path.join(OUT,'motion_frames',clip);os.makedirs(folder,exist_ok=True)
 scene.render.engine='BLENDER_WORKBENCH'
 scene.display.shading.light='STUDIO';scene.display.shading.color_type='MATERIAL'
 scene.display.shading.show_shadows=True;scene.display.shading.show_cavity=True
 scene.display.shading.cavity_type='BOTH';scene.display.shading.show_specular_highlight=False
 scene.display.shading.background_type='WORLD';scene.world.color=(.10,.12,.14)
 scene.camera=gallery_camera;scene.render.resolution_x=1200;scene.render.resolution_y=800
 for frame in range(1,last+1):
  scene.frame_set(frame);scene.render.filepath=os.path.join(folder,str(frame).zfill(4)+'.png');bpy.ops.render.render(write_still=True)
 print('Motion frames ready',clip,last)
