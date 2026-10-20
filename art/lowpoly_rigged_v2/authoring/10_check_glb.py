import json,struct,hashlib,math
from pathlib import Path
out=Path(__file__).resolve().parents[1]
def accessor(doc,blob,i):
 a=doc['accessors'][i];v=doc['bufferViews'][a['bufferView']]
 count={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]
 fmt={5120:'b',5121:'B',5122:'h',5123:'H',5125:'I',5126:'f'}[a['componentType']]
 width=struct.calcsize('<'+fmt*count);stride=v.get('byteStride',width);start=v.get('byteOffset',0)+a.get('byteOffset',0)
 rows=[struct.unpack_from('<'+fmt*count,blob,start+j*stride) for j in range(a['count'])]
 if a.get('normalized'):
  div={5121:255,5123:65535}[a['componentType']];rows=[tuple(x/div for x in r) for r in rows]
 return rows
results=[]
for path in sorted((out/'glb').glob('*.glb')):
 raw=path.read_bytes();magic,version,total=struct.unpack_from('<III',raw);assert magic==0x46546c67 and version==2 and total==len(raw)
 jlen,jtype=struct.unpack_from('<II',raw,12);assert jtype==0x4e4f534a
 doc=json.loads(raw[20:20+jlen]);blen,btype=struct.unpack_from('<II',raw,20+jlen);assert btype==0x004e4942;blob=raw[28+jlen:28+jlen+blen]
 assert len(doc.get('skins',[]))==1 and len(doc.get('animations',[]))==12
 skin=doc['skins'][0];checked=0;max_weight_error=0;max_quat_error=0
 for mesh in doc['meshes']:
  for p in mesh['primitives']:
   weights=accessor(doc,blob,p['attributes']['WEIGHTS_0']);joints=accessor(doc,blob,p['attributes']['JOINTS_0'])
   for w,j in zip(weights,joints):
    err=abs(sum(w)-1);max_weight_error=max(max_weight_error,err);assert err<1e-4
    assert all(0<=x<len(skin['joints']) for x in j);checked+=1
 for anim in doc['animations']:
  for channel in anim['channels']:
   s=anim['samplers'][channel['sampler']];times=accessor(doc,blob,s['input'])
   assert all(times[i][0]<times[i+1][0] for i in range(len(times)-1))
   vals=accessor(doc,blob,s['output']);assert all(math.isfinite(x) for r in vals for x in r)
   if channel['target']['path']=='rotation':
    for q in vals:
     err=abs(sum(x*x for x in q)-1);max_quat_error=max(max_quat_error,err);assert err<1e-3
 results.append({'file':path.name,'animations':12,'meshes':len(doc['meshes']),'joints':len(skin['joints']),'exported_vertex_weight_rows_checked':checked,'maximum_weight_sum_error':max_weight_error,'maximum_quaternion_norm_error':max_quat_error,'sha256':hashlib.sha256(raw).hexdigest()})
assert len(results)==9
report=json.loads((out/'validation_report.json').read_text(encoding='utf8'));report['glb_buffer_validation']=results;report['all_9_glb_buffers_pass']=True
(out/'validation_report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
print('PASS: 9 GLB files, 108 exported animation instances (NPC library/default share 12), normalized weights/quaternions, joint indices and timestamps.')
