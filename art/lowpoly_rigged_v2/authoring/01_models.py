import bpy, math, json, os, random, bmesh
from mathutils import Vector, Matrix, Quaternion
BASE=r'C:\Users\dagdf\Desktop\BaseProject_SE\art'
OUT=os.path.join(BASE,'lowpoly_rigged_v2')
os.makedirs(os.path.join(OUT,'glb'),exist_ok=True)
scene=bpy.data.scenes.new('SE_Rigged_Characters_v2')
bpy.context.window.scene=scene
scene.render.fps=30
scene.frame_start=1;scene.frame_end=31
scene.unit_settings.system='METRIC'
def collection(name):
 c=bpy.data.collections.new(name);scene.collection.children.link(c);return c
npc_coll=collection('01_NPC_SHARED_RIG_AND_PARTS')
animal_coll=collection('02_SEVEN_ANIMAL_RIGS')
review_coll=collection('03_REVIEW_ONLY')
stage=collection('04_LIGHTS_CAMERA')
with open(os.path.join(BASE,'lowpoly_kit_v1','asset_catalog.json'),encoding='utf8') as f:old_catalog=json.load(f)
npc_names=[a['mesh'] for a in old_catalog['assets'] if a['mesh'].startswith('NPC_')]
with bpy.data.libraries.load(os.path.join(BASE,'lowpoly_kit_v1','SE_Lowpoly_Kit_v1.blend'),link=False) as (src,dst):
 dst.objects=npc_names
npc_parts=[o for o in dst.objects if o]
for o in npc_parts:
 npc_coll.objects.link(o);o.hide_set(False);o.hide_render=False
 o['source_asset']=o.name;o['kit_version']='2.0'
materials={}
def mat(name,col):
 m=bpy.data.materials.new('MOB_MAT_'+name);m.diffuse_color=(*col,1);m.use_nodes=True
 n=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED');n.inputs['Base Color'].default_value=(*col,1);n.inputs['Roughness'].default_value=.85
 materials[name]=m;return m
for n,c in {'Tiger':(.60,.29,.075),'Dark':(.037,.031,.026),'White':(.70,.65,.50),'Wolf':(.26,.30,.30),'WolfLight':(.45,.47,.42),'Boar':(.16,.115,.078),'Bear':(.105,.068,.038),'Deer':(.43,.24,.11),'Goral':(.31,.29,.23),'Hare':(.43,.37,.28),'Pink':(.45,.24,.20),'Eye':(.018,.022,.018),'Amber':(.8,.47,.11),'Horn':(.22,.16,.095),'Ground':(.12,.15,.13)}.items():mat(n,c)
def rig_create(name,defs,coll):
 d=bpy.data.armatures.new(name+'_Skeleton');r=bpy.data.objects.new(name,d);coll.objects.link(r)
 bpy.ops.object.select_all(action='DESELECT');r.select_set(True);bpy.context.view_layer.objects.active=r;bpy.ops.object.mode_set(mode='EDIT')
 for bn,h,t,p in defs:
  b=d.edit_bones.new(bn);b.head=h;b.tail=t
  if p:b.parent=d.edit_bones[p]
  b.use_deform=bn!='root'
 bpy.ops.object.mode_set(mode='OBJECT')
 for pb in r.pose.bones:pb.rotation_mode='QUATERNION'
 r.show_in_front=True;r['forward']='-Y';r['up']='Z';r['animation_fps']=30;r['kit_version']='2.0'
 return r
NPC_DEFS=[('root',(0,0,0),(0,-.25,0),None),('pelvis',(0,0,1.08),(0,0,1.30),'root'),('spine',(0,0,1.30),(0,0,1.68),'pelvis'),('neck',(0,0,1.68),(0,0,2.04),'spine'),('head',(0,0,2.04),(0,0,2.95),'neck')]
for sign,side in [(1,'L'),(-1,'R')]:
 NPC_DEFS += [('upper_arm.'+side,(sign*.4,0,1.68),(sign*.59,0,1.43),'spine'),('forearm.'+side,(sign*.59,0,1.43),(sign*.72,-.03,1.18),'upper_arm.'+side),('hand.'+side,(sign*.72,-.03,1.18),(sign*.74,-.035,1.05),'forearm.'+side),('thigh.'+side,(sign*.21,0,1.03),(sign*.21,-.045,.62),'pelvis'),('shin.'+side,(sign*.21,-.045,.62),(sign*.21,0,.20),'thigh.'+side),('foot.'+side,(sign*.21,0,.20),(sign*.21,-.25,.08),'shin.'+side)]
npc_rig=rig_create('RIG_NPC_Common',NPC_DEFS,npc_coll)
def weights(o,index,groups):
 for name,w in groups.items():
  if w>1e-6:
   vg=o.vertex_groups.get(name) or o.vertex_groups.new(name=name);vg.add([index],w,'REPLACE')
def bind(o,rig):
 o.parent=rig;o.matrix_parent_inverse=Matrix.Identity(4)
 mod=o.modifiers.new('Skin_'+rig.name,'ARMATURE');mod.object=rig
 mod.use_vertex_groups=True;mod.use_deform_preserve_volume=True
def clamp(v,a=0,b=1):return max(a,min(b,v))
# Add joint rings to the v1 low-poly limb surfaces before skinning.
for o in npc_parts:
 slot=o['part_slot']
 if slot in ['body','legs','torso']:
  bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.subdivide_edges(bm,edges=list(bm.edges),cuts=2,use_grid_fill=True);bm.to_mesh(o.data);bm.free();o.data.update()
 for v in o.data.vertices:
  x,y,z=v.co;side='L' if x>=0 else 'R'
  if slot in ['head','face','hair','headwear']:g={'head':1}
  elif slot=='feet':g={'foot.'+side:1}
  elif slot=='legs':
   knee=clamp((z-.48)/.27);ankle=clamp((.34-z)/.16)
   g={'thigh.'+side:knee,'shin.'+side:(1-knee)*(1-ankle),'foot.'+side:(1-knee)*ankle}
  elif slot=='body':
   if abs(x)<.23:g={'neck':1}
   else:
    elbow=clamp((z-1.31)/.23);hand=clamp((1.30-z)/.16)
    g={'upper_arm.'+side:elbow,'forearm.'+side:(1-elbow)*(1-hand),'hand.'+side:(1-elbow)*hand}
  elif slot=='torso':
   if abs(x)>.38 and z>1.38:g={'upper_arm.'+side:clamp((abs(x)-.32)/.24),'spine':1-clamp((abs(x)-.32)/.24)}
   else:
    sp=clamp((z-1.15)/.38);skirt=clamp((1.12-z)/.4)*.65
    g={'spine':sp,'pelvis':(1-sp)*(1-skirt),'thigh.'+side:(1-sp)*skirt}
  elif slot=='back':g={'spine':1}
  elif slot=='weapon':g={'hand.L' if o['part_index']!=1 else 'hand.R':1}
  else:g={'pelvis':1}
  weights(o,v.index,g)
 bind(o,npc_rig)
 o['rig']='RIG_NPC_Common';o['skin_method']='explicit slot/joint weights';o['part_index']=int(o['part_index'])
# Bone-tagged low-poly creature pieces retain their explicit weights when joined.
pieces=[]
def piece(o,ma,bone):
 for c in list(o.users_collection):c.objects.unlink(o)
 animal_coll.objects.link(o);o.data.materials.append(materials[ma])
 if isinstance(bone,str):bone={bone:1}
 for bn,w in bone.items():
  vg=o.vertex_groups.new(name=bn);vg.add(list(range(len(o.data.vertices))),w,'REPLACE')
 pieces.append(o);return o
def ico(p,s,ma,bone,sub=1):
 bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub,radius=1,location=p);o=bpy.context.object;o.scale=s;return piece(o,ma,bone)
def cone_between(a,b,r1,r2,ma,bone,n=8):
 a,b=Vector(a),Vector(b);bpy.ops.mesh.primitive_cone_add(vertices=n,radius1=r1,radius2=r2,depth=(b-a).length,location=(a+b)/2);o=bpy.context.object;o.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler();return piece(o,ma,bone)
def surface(v,f,ma,bone):
 d=bpy.data.meshes.new('surface');d.from_pydata(v,[],f);d.update();o=bpy.data.objects.new('surface',d);animal_coll.objects.link(o);return piece(o,ma,bone)
species=[
 {'id':'Tiger','label':'호랑이','diet':'carnivore','danger':'high','fur':'Tiger','length':2.15,'width':.47,'hip':1.25,'front':-.75,'rear':.72,'head_y':-1.32,'head_z':1.55,'head_size':(.38,.42,.36),'paw':.17,'walk_duty':.66,'run_gait':'gallop','size':1},
 {'id':'Wolf','label':'늑대','diet':'carnivore','danger':'high','fur':'Wolf','length':1.9,'width':.32,'hip':1.17,'front':-.65,'rear':.64,'head_y':-1.14,'head_z':1.50,'head_size':(.25,.33,.29),'paw':.12,'walk_duty':.65,'run_gait':'gallop','size':1},
 {'id':'Boar','label':'멧돼지','diet':'omnivore','danger':'high','fur':'Boar','length':1.9,'width':.48,'hip':.85,'front':-.62,'rear':.60,'head_y':-1.12,'head_z':.90,'head_size':(.32,.47,.34),'paw':.11,'walk_duty':.68,'run_gait':'gallop','size':1},
 {'id':'Bear','label':'곰','diet':'omnivore','danger':'high','fur':'Bear','length':2.12,'width':.60,'hip':1.22,'front':-.66,'rear':.65,'head_y':-1.18,'head_z':1.48,'head_size':(.35,.40,.35),'paw':.20,'walk_duty':.70,'run_gait':'gallop','size':1},
 {'id':'Deer','label':'사슴','diet':'herbivore','danger':'low','fur':'Deer','length':1.8,'width':.30,'hip':1.37,'front':-.59,'rear':.59,'head_y':-1.02,'head_z':2.02,'head_size':(.21,.35,.25),'paw':.085,'walk_duty':.66,'run_gait':'gallop','size':1},
 {'id':'Goral','label':'산양','diet':'herbivore','danger':'low','fur':'Goral','length':1.46,'width':.35,'hip':.94,'front':-.47,'rear':.47,'head_y':-.90,'head_z':1.34,'head_size':(.21,.30,.26),'paw':.085,'walk_duty':.67,'run_gait':'gallop','size':1},
 {'id':'Hare','label':'토끼','diet':'herbivore','danger':'low','fur':'Hare','length':.96,'width':.26,'hip':.47,'front':-.27,'rear':.27,'head_y':-.55,'head_z':.71,'head_size':(.20,.23,.20),'paw':.09,'walk_duty':.67,'run_gait':'bound','size':1},
]
animals=[]
for cfg in species:
 sid=cfg['id'];h=cfg['hip'];w=cfg['width'];fy=cfg['front'];ry=cfg['rear'];hy=cfg['head_y'];hz=cfg['head_z'];fur=cfg['fur'];paw=cfg['paw'];small=sid=='Hare'
 pelvis=(0,ry*.65,h);chest=(0,fy*.7,h+.10);neck=(0,fy-.12,h+.15);head=(0,hy,hz)
 tailbase=(0,ry+.22,h+.12);tailend=(0,ry+.65,h-.1)
 if sid in ['Wolf','Tiger']:tailend=(0,ry+1.05,h-.30)
 defs=[('root',(0,0,0),(0,-.2,0),None),('pelvis',pelvis,(0,ry*.2,h+.12),'root'),('spine',chest,(0,fy*.85,h+.2),'pelvis'),('neck',neck,head,'spine'),('head',head,(0,hy-.3,hz),'neck'),('jaw',(0,hy-.05,hz-.12),(0,hy-.35,hz-.12),'head'),('tail_01',tailbase,tailend,'pelvis'),('tail_02',tailend,tuple(Vector(tailend)+Vector((0,.35,.10))),'tail_01')]
 limbs={}
 for front in [True,False]:
  for s,side in [(1,'L'),(-1,'R')]:
   kind='F' if front else 'H';key=kind+side;x=s*w*.73;y=fy if front else ry
   top=Vector((x,y,h+.02 if front else h));knee=Vector((x,y+(.12 if front else -.19)*(.45 if small else 1),h*.54));ankle=Vector((x,y+(-.015 if front else .07),paw*1.15));toe=ankle+Vector((0,-paw*1.65,-paw*.65))
   upper='upper_'+key;lower='lower_'+key;foot='foot_'+key
   defs.extend([(upper,top,knee,'spine' if front else 'pelvis'),(lower,knee,ankle,upper),(foot,ankle,toe,lower)])
   limbs[key]={'upper':upper,'lower':lower,'foot':foot,'hip':top,'knee':knee,'ankle':ankle,'toe':toe,'front':front}
 rig=rig_create('RIG_MOB_'+sid,defs,animal_coll)
 ico((0,.08,h*.96),(w,cfg['length']*.5,h*.35),fur,{'pelvis':.55,'spine':.45},2)
 ico((0,fy*.65,h+.02),(w*1.06,cfg['length']*.28,h*.37),fur,'spine',2)
 if sid=='Bear':ico((0,fy*.72,h+.30),(w*.90,.48,.38),fur,'spine',2)
 if sid=='Hare':ico((0,.20,.50),(w*1.18,.38,.28),fur,'pelvis',2)
 cone_between(neck,head,w*.70,cfg['head_size'][0]*.86,fur,{'neck':.7,'head':.3})
 ico(head,cfg['head_size'],fur,'head',2)
 muzzle_y=hy-cfg['head_size'][1]*.78
 muzzle_z=hz-.10
 muzzle_s=(cfg['head_size'][0]*.75,.23 if sid in ['Wolf','Boar','Deer','Goral'] else .16,.13)
 ico((0,muzzle_y,muzzle_z),muzzle_s,'WolfLight' if sid=='Wolf' else 'White' if sid in ['Tiger','Bear','Goral','Hare'] else fur,'head',1)
 ico((0,muzzle_y-muzzle_s[1]*.78,muzzle_z+.025),(muzzle_s[0]*.55,.065,.055),'Pink' if small or sid=='Boar' else 'Dark','head')
 ico((0,muzzle_y+.03,muzzle_z-.10),(muzzle_s[0]*.78,muzzle_s[1]*.75,.055),fur,'jaw')
 for s in [-1,1]:
  ex=s*cfg['head_size'][0]*.84
  ico((ex,hy-.15,hz+.075),(.045 if not small else .035,.044,.044),'Amber' if sid=='Tiger' else 'Eye','head')
  if sid in ['Wolf','Goral','Deer']:
   earhead=(s*cfg['head_size'][0]*.8,hy+.04,hz+cfg['head_size'][2]*.65);eartip=(s*cfg['head_size'][0]*1.25,hy+.08,hz+cfg['head_size'][2]+(.28 if sid=='Deer' else .16))
   cone_between(earhead,eartip,.12,0,fur,'head',4)
  elif sid=='Hare':
   earhead=(s*.105,hy+.04,hz+.15);eartip=(s*.18,hy+.13,hz+.72)
   cone_between(earhead,eartip,.105,.045,fur,'head',6);cone_between(Vector(earhead)+Vector((0,-.025,.06)),Vector(eartip)+Vector((0,-.025,-.05)),.060,.025,'Pink','head',5)
  else:ico((s*cfg['head_size'][0]*.77,hy+.04,hz+cfg['head_size'][2]*.85),(.12,.09,.13),fur,'head')
 for key,l in limbs.items():
  radius=w*(.36 if l['front'] else .45)
  if sid=='Hare' and not l['front']:radius=.15
  cone_between(l['hip'],l['knee'],radius,radius*.64,fur,l['upper'])
  ico(l['knee'],(radius*.75,)*3,fur,{l['upper']:.5,l['lower']:.5})
  cone_between(l['knee'],l['ankle'],radius*.63,paw*.64,fur,l['lower'])
  footmid=(l['ankle']+l['toe'])/2;footmid.z-=paw*.275
  ico(footmid,(paw,paw*1.7,paw*.55),'Dark' if sid in ['Deer','Goral','Boar'] else fur,l['foot'])
  if sid=='Hare' and not l['front']:ico((footmid.x,footmid.y-.06,footmid.z),(paw*1.15,paw*2.4,paw*.55),fur,l['foot'])
 if sid in ['Wolf','Tiger']:
  cone_between(tailbase,tailend,.15 if sid=='Wolf' else .085,.11 if sid=='Wolf' else .06,fur,'tail_01')
  cone_between(tailend,Vector(tailend)+Vector((0,.35,.10)),.11 if sid=='Wolf' else .06,.015,'White' if sid=='Wolf' else 'Dark','tail_02')
 else:ico(tailbase,(.13,.17,.12),'White' if sid in ['Deer','Hare'] else fur,'tail_01')
 if sid=='Tiger':
  for s in [-1,1]:
   for j in range(6):
    y=-.6+j*.25;x=s*(w*.95);z=h+.05
    surface([(x,y-.08,z+.22),(x*1.025,y+.025,z+.08),(x*.94,y+.07,z-.20)],[(0,1,2)],'Dark','spine' if y<0 else 'pelvis')
   for z in [hz+.18,hz+.03]:ico((s*.30,hy-.24,z),(.07,.032,.025),'Dark','head')
 if sid=='Boar':
  for s in [-1,1]:cone_between((s*.21,muzzle_y+.06,muzzle_z-.12),(s*.31,muzzle_y-.06,muzzle_z+.14),.07,.01,'White','jaw',6)
  for j in range(6):cone_between((0,-.4+j*.18,h+.28),(0,-.4+j*.18,h+.48),.085,0,'Dark','spine' if j<3 else 'pelvis',4)
 if sid=='Deer':
  for s in [-1,1]:
   a=Vector((s*.14,hy+.13,hz+.20));b=Vector((s*.24,hy+.25,hz+.78));c=Vector((s*.40,hy+.35,hz+1.02))
   cone_between(a,b,.065,.035,'Horn','head',6);cone_between(b,c,.035,.006,'Horn','head',5)
   cone_between(a.lerp(b,.65),(s*.44,hy-.02,hz+.72),.035,.005,'Horn','head',5)
  for s in [-1,1]:
   for j in range(5):ico((s*w*.92,-.2+j*.18,h+.10),(.045,.05,.045),'White','spine' if j<2 else 'pelvis')
 if sid=='Goral':
  for s in [-1,1]:cone_between((s*.11,hy+.10,hz+.20),(s*.13,hy+.30,hz+.60),.065,.008,'Dark','head',7)
 bpy.ops.object.select_all(action='DESELECT')
 for p in pieces:p.select_set(True)
 bpy.context.view_layer.objects.active=pieces[0];bpy.ops.object.join();ob=bpy.context.object
 ob.name='MOB_'+sid+'_01';ob.data.name='MESH_'+ob.name
 scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
 for poly in ob.data.polygons:poly.use_smooth=False
 bind(ob,rig);ob['species_id']=sid;ob['display_name']=cfg['label'];ob['diet']=cfg['diet'];ob['danger']=cfg['danger'];ob['mob_index']=len(animals)+1
 ob['rig']=rig.name;ob['kit_version']='2.0';pieces.clear()
 animals.append({'cfg':cfg,'rig':rig,'mesh':ob,'limbs':limbs})
targets=[{'id':'NPC','rig':npc_rig,'meshes':npc_parts,'biped':True}]+[{'id':a['cfg']['id'],'rig':a['rig'],'meshes':[a['mesh']],'biped':False,'animal':a} for a in animals]
bpy.app.driver_namespace['SE_RIG_V2']=globals().copy()
print('MODELS READY: NPC',len(npc_parts),'modules /',len(npc_rig.data.bones),'bones; animal species',len(animals))
