# Run in the SE_RIG_V2 authoring namespace. Analytic two-link IK is baked to FK keys.
FPS=30
for target in targets:
 if target['rig'].animation_data:target['rig'].animation_data.action=None
for act in list(bpy.data.actions):
 if act.get('rig_id') in [t['id'] for t in targets]:bpy.data.actions.remove(act)
actions_by_id={};animation_specs=[];contact_samples={};reach_stats={};reach_details={}
def ease(t):t=clamp(t);return t*t*(3-2*t)
def rz(a):return Matrix.Rotation(a,4,'Z')
def rx(a):return Matrix.Rotation(a,4,'X')
def transform_point(M,p):return M@Vector(p)
def segment_matrix(bone,a,b,reference=None):
 reference=Matrix.Identity(4) if reference is None else reference
 a,b=Vector(a),Vector(b);rest=reference.to_3x3()@(bone.tail_local-bone.head_local)
 q=rest.rotation_difference(b-a)
 return Matrix.Translation(a)@q.to_matrix().to_4x4()@reference@bone.matrix_local.to_3x3().to_4x4()
def solve_two(a,c,l1,l2,pole):
 a,c=Vector(a),Vector(c);v=c-a;actual=v.length
 d=clamp(actual,abs(l1-l2)+1e-5,l1+l2-1e-5);direction=v.normalized()
 c=a+direction*d
 along=(l1*l1-l2*l2+d*d)/(2*d);height=math.sqrt(max(0,l1*l1-along*along))
 p=Vector(pole);p-=direction*p.dot(direction)
 if p.length<1e-6:p=Vector((1,0,0))
 knee=a+direction*along+p.normalized()*height
 return knee,c,max(0,actual-(l1+l2))
def curve_channels(action):
 curves=[]
 for layer in action.layers:
  for strip in layer.strips:
   for slot in action.slots:
    try:curves.extend(strip.channelbag(slot).fcurves)
    except (AttributeError,RuntimeError):pass
 return curves
def key_pose(rig,desired,frame):
 for bone in rig.data.bones:
  pb=rig.pose.bones[bone.name];D=desired[bone.name]
  if bone.parent:
   B=bone.matrix_local.inverted()@bone.parent.matrix_local@desired[bone.parent.name].inverted()@D
  else:B=bone.matrix_local.inverted()@D
  loc,rot,sc=B.decompose()
  # Quaternion hemisphere continuity prevents interpolation taking the long arc.
  if pb.rotation_quaternion.dot(rot)<0:rot.negate()
  pb.location=loc;pb.rotation_quaternion=rot;pb.scale=sc
  pb.keyframe_insert('location',frame=frame,group=bone.name)
  pb.keyframe_insert('rotation_quaternion',frame=frame,group=bone.name)
  pb.keyframe_insert('scale',frame=frame,group=bone.name)
def root_path(t,duration,speed,yaw_total=0,turn=False):
 if turn:
  omega=yaw_total/duration
  if abs(omega)>1e-7:return Vector((speed/omega*(1-math.cos(omega*t)),-speed/omega*math.sin(omega*t),0)),omega*t
 return Vector((0,-speed*t,0)),0
def foot_cycle(rest,t,T,offset,duty,stride,lift,speed,angle=0):
 phase=(t/T+offset)%1;start=t-phase*T
 ra,ya=root_path(start,T,speed,angle,abs(angle)>0)
 rb,yb=root_path(start+T,T,speed,angle,abs(angle)>0)
 local=Vector(rest);local.y-=stride/2
 anchor=ra+rz(ya).to_3x3()@local
 nxt=rb+rz(yb).to_3x3()@local
 stance=phase<duty
 if stance:return anchor,ya,True
 u=(phase-duty)/(1-duty);point=anchor.lerp(nxt,ease(u));point.z+=lift*math.sin(math.pi*u)
 return point,ya+(yb-ya)*ease(u),False
CLIPS=[('Idle',60,'idle',False,0),('Walk',32,'walk',False,0),('Walk_IP',32,'walk',True,0),('Run',22,'run',False,0),('Run_IP',22,'run',True,0),('Turn_L45',24,'turn',False,45),('Turn_R45',24,'turn',False,-45),('Turn_L90',32,'turn',False,90),('Turn_R90',32,'turn',False,-90),('WalkTurn_L45',32,'walk',False,45),('WalkTurn_R45',32,'walk',False,-45),('Jump',36,'jump',False,0)]
for target in targets:
 rig=target['rig'];sid=target['id'];biped=target['biped'];bones=rig.data.bones
 if biped:
  h=1.03;limbs={}
  for side in ['L','R']:
   u='thigh.'+side;l='shin.'+side;f='foot.'+side
   limbs[side]={'upper':u,'lower':l,'foot':f,'hip':bones[u].head_local.copy(),'knee':bones[l].head_local.copy(),'ankle':bones[f].head_local.copy(),'toe':bones[f].tail_local.copy(),'front':False}
 else:h=target['animal']['cfg']['hip'];limbs=target['animal']['limbs']
 actions_by_id[sid]={};reach_stats[sid]=0
 for clip,n,kind,inplace,angle_deg in CLIPS:
  T=n/FPS;angle=math.radians(angle_deg);duty=.63 if kind!='run' else .39
  if not biped:duty=target['animal']['cfg']['walk_duty'] if kind!='run' else .30
  if not biped and sid=='Hare' and kind=='run':duty=.28
  stride=(.48 if biped else h*.46) if kind!='run' else (.65 if biped else h*.85)
  if sid=='Hare':stride=.15 if kind!='run' else .33
  speed=stride/duty/T if kind in ['walk','run'] else 0
  lift=(.13 if biped else h*.14) if kind!='run' else (.23 if biped else h*.29)
  action=bpy.data.actions.new(sid+'__'+clip);rig.animation_data_create();rig.animation_data.action=action
  action['clip_name']=clip;action['rig_id']=sid;action['fps']=30;action['loop']=kind in ['idle','walk','run'];action['in_place']=inplace
  action['root_motion']=not inplace and kind in ['walk','run','turn','jump'];action['turn_angle_degrees']=angle_deg
  samples=[]
  for frame in range(1,n+2):
   t=(frame-1)/FPS;u=t/T;phase=math.tau*u
   rootpos,yaw=root_path(t,T,speed,angle,kind in ['walk','run'] and angle!=0)
   if kind=='turn':rootpos=Vector((0,0,0));yaw=angle*ease(u)
   if kind=='jump':
    flight=clamp((u-.22)/.53);rootpos=Vector((0,-(.68 if biped else h*.65)*ease(flight),(.62 if biped else h*.46)*4*flight*(1-flight)))
   origin=rootpos.copy()
   foot_targets={};foot_yaws={};stance={}
   for key,l in limbs.items():
    rest=l['ankle']
    if kind in ['walk','run']:
     if biped:offset=0 if key=='L' else .5
     elif sid=='Hare':offset=0 if key.startswith('F') else .5
     elif kind=='walk':offset={'FL':0,'HR':.25,'FR':.5,'HL':.75}[key]
     else:offset={'FL':0,'FR':.12,'HL':.50,'HR':.62}[key]
     point,fyaw,on=foot_cycle(rest,t,T,offset,duty,stride,lift,speed,angle)
    elif kind=='turn':
     if biped:first=key=='L'
     else:first=key in ['FL','HR']
     if biped:
      q=clamp(u*2) if first else clamp((u-.5)*2);fyaw=angle*ease(q)
     else:
      half=0 if u<.5 else 1;local=(u-half*.5)*2
      q=clamp(local*2) if first else clamp((local-.5)*2);fyaw=angle*(half*.5+.5*ease(q))
     point=rz(fyaw).to_3x3()@Vector(rest);point.z+=math.sin(math.pi*q)*(.15 if biped else h*.13);on=q in [0,1]
    elif kind=='jump':
     fyaw=0;point=Vector(rest)+origin;on=u<.22 or u>.75
     if not on:
      fold=math.sin(math.pi*clamp((u-.22)/.53));point.z+=(.20 if biped else h*.21)*fold;point.y+=(.10 if biped else -.10*h)*fold
     if u>.75:point=Vector(rest)+Vector((0,origin.y,0))
    else:point=Vector(rest);fyaw=0;on=True
    foot_targets[key]=point;foot_yaws[key]=fyaw;stance[key]=on
   if kind=='idle':bob=-.065*h+.008*h*math.sin(phase);lean=.0
   elif kind=='turn':bob=-.10*h-.025*h*math.sin(math.pi*u)**2;lean=.0
   elif kind=='jump':
    if u<.22:bob=-.065*h-.21*h*math.sin(math.pi*u/.22)
    elif u>.75:bob=-.065*h-.18*h*math.sin(math.pi*(u-.75)/.25)
    else:bob=-.06*h
    lean=.10*math.sin(math.pi*u)
   else:
    bob=-(.075 if kind=='walk' else .11)*h+(.016 if kind=='walk' else .035)*h*math.cos(2*phase)
    lean=.055 if kind=='walk' else .13
   bodyrot=rz(yaw)@rx(lean)
   center=bones['pelvis'].head_local.copy()
   def bodypoint(v):return origin+rz(yaw).to_3x3()@center+Vector((0,0,bob))+bodyrot.to_3x3()@(Vector(v)-center)
   # Enforce reachable stance before solving, so planted paws stay on the ground.
   for key,l in limbs.items():
    top=bodypoint(l['hip']);foot=foot_targets[key]
    L=(Vector(l['knee'])-Vector(l['hip'])).length+(Vector(l['ankle'])-Vector(l['knee'])).length
    horizontal=Vector((top.x-foot.x,top.y-foot.y,0)).length
    limit=foot.z+math.sqrt(max(.001,(L*.985)**2-horizontal**2))
    if top.z>limit:bob-=top.z-limit
   desired={'root':Matrix.Translation(origin)@rz(yaw)@bones['root'].matrix_local.to_3x3().to_4x4()}
   for bn in ['pelvis','spine','neck','head']:
    rest=bones[bn];rot=bodyrot
    if bn=='head':rot=bodyrot@rz(.035*math.sin(phase) if kind=='idle' else .012*math.sin(phase))
    desired[bn]=Matrix.Translation(bodypoint(rest.head_local))@rot@rest.matrix_local.to_3x3().to_4x4()
   for key,l in limbs.items():
    top=bodypoint(l['hip']);foot=foot_targets[key]
    a=(Vector(l['knee'])-Vector(l['hip'])).length;b=(Vector(l['ankle'])-Vector(l['knee'])).length
    pole=rz(yaw).to_3x3()@Vector((0,-1 if biped or not l['front'] else 1,0))
    knee,ankle,error=solve_two(top,foot,a,b,pole);reach_stats[sid]=max(reach_stats[sid],error)
    if error>reach_details.get((sid,clip),(0,None,None))[0]:reach_details[(sid,clip)]=(error,frame,key)
    desired[l['upper']]=segment_matrix(bones[l['upper']],top,knee,rz(yaw))
    desired[l['lower']]=segment_matrix(bones[l['lower']],knee,ankle,rz(yaw))
    toe=ankle+rz(foot_yaws[key]).to_3x3()@(Vector(l['toe'])-Vector(l['ankle']))
    desired[l['foot']]=segment_matrix(bones[l['foot']],ankle,toe,rz(foot_yaws[key]))
    if stance[key] and kind in ['walk','run'] and not inplace:samples.append({'frame':frame,'foot':key,'point':list(ankle),'phase':(t/T+(0 if biped and key=='L' else .5 if biped else {'FL':0,'HR':.25,'FR':.5,'HL':.75}[key] if kind=='walk' else {'FL':0,'FR':.12,'HL':.5,'HR':.62}[key]))%1})
   if biped:
    for side,sign in [('L',1),('R',-1)]:
     swing=(.10 if kind=='walk' else .20)*math.sin(phase+(math.pi if side=='L' else 0)) if kind in ['walk','run'] else 0
     a=bones['upper_arm.'+side];b=bones['forearm.'+side];hand=bones['hand.'+side]
     shoulder=bodypoint(a.head_local);wrist=bodypoint((sign*.58,swing,1.20))
     if kind=='jump':wrist+=rz(yaw).to_3x3()@Vector((sign*.06,-.18*math.sin(math.pi*u),.12*math.sin(math.pi*u)+max(0,-bob-.065*h)))
     elbow,wrist,err=solve_two(shoulder,wrist,a.length,b.length,rz(yaw).to_3x3()@Vector((sign,0,.12)))
     desired[a.name]=segment_matrix(a,shoulder,elbow,bodyrot);desired[b.name]=segment_matrix(b,elbow,wrist,bodyrot)
     desired[hand.name]=segment_matrix(hand,wrist,wrist+bodyrot.to_3x3()@(hand.tail_local-hand.head_local),bodyrot)
   else:
    rest=bones['jaw'];desired['jaw']=Matrix.Translation(bodypoint(rest.head_local))@bodyrot@rx(.025*math.sin(phase)**2 if kind=='idle' else .01)@rest.matrix_local.to_3x3().to_4x4()
    prevtail=None
    for j,bn in enumerate(['tail_01','tail_02']):
     rest=bones[bn];a=bodypoint(rest.head_local) if j==0 else prevtail
     rot=bodyrot@rz((.13 if sid in ['Tiger','Wolf'] else .05)*math.sin(phase+j*.5))
     end=a+rot.to_3x3()@(rest.tail_local-rest.head_local);desired[bn]=segment_matrix(rest,a,end,bodyrot);prevtail=end
   if inplace:
    inv=Matrix.Translation(-origin)
    desired={name:inv@M for name,M in desired.items()}
   key_pose(rig,desired,frame)
  for fc in curve_channels(action):
   for kp in fc.keyframe_points:kp.interpolation='LINEAR'
  marker=action.pose_markers.new('LOOP' if kind in ['idle','walk','run'] else 'START');marker.frame=1
  if kind=='jump':
   for name,fr in [('TAKEOFF',9),('APEX',17),('LAND_CONTACT',28),('RECOVER',37)]:action.pose_markers.new(name).frame=fr
  action.use_fake_user=True;actions_by_id[sid][clip]=action;contact_samples[(sid,clip)]=samples
  animation_specs.append({'rig_id':sid,'clip':clip,'action':action.name,'start':1,'end':n+1,'fps':30,'duration_seconds':T,'loop':kind in ['idle','walk','run'],'root_motion':bool(action['root_motion']),'in_place':inplace,'turn_degrees':angle_deg,'expected_speed':0 if inplace else speed,'root_displacement_blender':list(origin) if not inplace else [0,0,0],'contact_duty':duty if kind in ['walk','run'] else None})
 rig.animation_data.action=actions_by_id[sid]['Idle'];rig['animation_clips']=json.dumps(list(actions_by_id[sid]))
scene.frame_set(1)
print('ANIMATION READY',len(animation_specs),'baked clips; reach overextension max',reach_stats)
