"""Build the photo-inspired coastal temple as native glTF 2.0 geometry (stdlib only)."""
import json
import math
import random
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / 'art' / 'coastal_temple_v1'
COLORS = {'stone':(.43,.45,.42), 'darkstone':(.24,.27,.26), 'rock':(.35,.34,.29),
          'roof':(.075,.095,.10), 'tile':(.16,.19,.19), 'red':(.38,.095,.065),
          'wood':(.16,.07,.04), 'green':(.065,.24,.18), 'gold':(.55,.37,.10),
          'wall':(.56,.47,.32), 'ivory':(.64,.65,.58), 'glass':(.035,.055,.05)}


class Mesh:
    def __init__(self):
        self.groups = {}

    def tri(self, a, b, c, material):
        u = [b[i]-a[i] for i in range(3)]
        v = [c[i]-a[i] for i in range(3)]
        n = [u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
        length = math.sqrt(sum(x*x for x in n))
        if length < 1e-9:
            return
        n = [x/length for x in n]
        self.groups.setdefault(material, []).extend((*p, *n) for p in (a,b,c))

    def quad(self,a,b,c,d,mat):
        self.tri(a,b,c,mat)
        self.tri(a,c,d,mat)

    def box(self,x,z,w,d,lo,hi,mat):
        a,b,c,e = [(x-w,hi,z-d),(x+w,hi,z-d),(x+w,hi,z+d),(x-w,hi,z+d)]
        f,g,h,i = [(x-w,lo,z-d),(x+w,lo,z-d),(x+w,lo,z+d),(x-w,lo,z+d)]
        self.quad(a,e,c,b,mat)
        self.quad(f,g,h,i,mat)
        self.quad(a,b,g,f,mat)
        self.quad(b,c,h,g,mat)
        self.quad(c,e,i,h,mat)
        self.quad(e,a,f,i,mat)

    def ellipsoid(self,x,z,y,rx,ry,rz,mat,seed=0):
        rng=random.Random(seed)
        rings=[]
        for j in range(9):
            t=math.pi*j/8
            ring=[]
            for k in range(12):
                a=2*math.pi*k/12
                rough=1+(rng.uniform(-.11,.11) if mat=='rock' else 0)
                ring.append((x+rx*math.sin(t)*math.cos(a)*rough,y+ry*math.cos(t)*rough,z+rz*math.sin(t)*math.sin(a)*rough))
            rings.append(ring)
        for j in range(8):
            for k in range(12):
                self.quad(rings[j][k],rings[j+1][k],rings[j+1][(k+1)%12],rings[j][(k+1)%12],mat)

    def roof(self,w,d,base,rise):
        def at(x,z):
            q=abs(z)/d
            y=base+rise*(1-q**.8)+.23*q**6+.18*(abs(x)/w)**8*q**3
            return (x,y,z)
        for i in range(20):
            x0=-w+2*w*i/20
            x1=-w+2*w*(i+1)/20
            for j in range(12):
                z0=-d+2*d*j/12
                z1=-d+2*d*(j+1)/12
                self.quad(at(x0,z0),at(x0,z1),at(x1,z1),at(x1,z0),'roof')
        # Raised tile ribs follow the curved eaves, not a flat triangular silhouette.
        for i in range(35):
            x=-w+2*w*i/34
            for j in range(12):
                za=-d+2*d*j/12
                zb=-d+2*d*(j+1)/12
                a=at(x-.018,za); b=at(x+.018,za)
                c=at(x+.018,zb); e=at(x-.018,zb)
                self.quad((a[0],a[1]+.025,a[2]),(e[0],e[1]+.025,e[2]),(c[0],c[1]+.025,c[2]),(b[0],b[1]+.025,b[2]),'tile')
        self.box(0,0,w+.05,.055,base+rise-.015,base+rise+.11,'tile')
        for z in (-d,d):
            for i in range(20):
                x=-w+2*w*(i+.5)/20
                y=at(x,z)[1]
                self.box(x,z,w/20,.04,y-.07,y+.015,'tile')

    def hall(self,w,d,height):
        self.box(0,0,w+.16,d+.16,0,.22,'stone')
        self.box(0,0,w,d,.22,height,'red')
        for i in range(7):
            x=-w+2*w*i/6
            self.box(x,d+.03,.055,.055,.22,height,'wood')
            self.box(x,d+.07,.14,.11,height-.18,height-.10,'green')
            self.box(x,d+.12,.20,.14,height-.08,height+.04,'green')
        for i in range(6):
            x=-w+2*w*(i+.5)/6
            self.box(x,d+.015,w/6-.075,.025,.35,height-.32,'glass')
            for offset in (-.17,0,.17):
                self.box(x+offset,d+.05,.014,.018,.35,height-.32,'gold')
            self.box(x,d+.065,w/6-.08,.02,.9,.93,'wood')
        self.box(0,d+.08,w,.08,height-.30,height-.19,'green')
        self.box(0,d+.10,.43,.03,height-.17,height+.08,'wood')
        for x in (-.27,0,.27):
            self.box(x,d+.14,.04,.015,height-.10,height+.01,'gold')
        self.roof(w+.38,d+.36,height,.66)
        for j in range(5):
            self.box(0,d+.18+j*.16,.7,.09,0,.22-j*.038,'stone')

    def railing(self,x,z,along_x,length):
        count=max(2,int(length/.45))
        for i in range(count+1):
            q=-length/2+length*i/count
            px,pz=(x+q,z) if along_x else (x,z+q)
            self.box(px,pz,.055,.055,0,.48,'ivory')
            self.ellipsoid(px,pz,.51,.075,.07,.075,'ivory')
        for y in (.20,.39):
            self.box(x,z,length/2 if along_x else .045,.045 if along_x else length/2,y,y+.045,'ivory')

    def save(self,name):
        binary=bytearray(); views=[]; accessors=[]; primitives=[]; materials=[]
        def accessor(values,kind):
            while len(binary)%4: binary.append(0)
            start=len(binary)
            flat=[x for p in values for x in p]
            binary.extend(struct.pack('<'+'f'*len(flat),*flat))
            views.append({'buffer':0,'byteOffset':start,'byteLength':len(binary)-start,'target':34962})
            a={'bufferView':len(views)-1,'componentType':5126,'count':len(values),'type':kind}
            if kind=='VEC3':
                a['min']=[min(p[i] for p in values) for i in range(3)]
                a['max']=[max(p[i] for p in values) for i in range(3)]
            accessors.append(a)
            return len(accessors)-1
        for mat,verts in self.groups.items():
            materials.append({'name':'Coastal_'+mat,'doubleSided':True,'pbrMetallicRoughness':{'baseColorFactor':[*COLORS[mat],1],'metallicFactor':0,'roughnessFactor':.85}})
            primitives.append({'attributes':{'POSITION':accessor([v[:3] for v in verts],'VEC3'),'NORMAL':accessor([v[3:] for v in verts],'VEC3')},'material':len(materials)-1,'mode':4})
        data={'asset':{'version':'2.0','generator':'BaseProject coastal temple generator'},'scene':0,'scenes':[{'nodes':[0]}],
              'nodes':[{'name':name,'mesh':0}],'meshes':[{'name':name,'primitives':primitives}],
              'materials':materials,'accessors':accessors,'bufferViews':views,'buffers':[{'byteLength':len(binary)}]}
        js=json.dumps(data,separators=(',',':')).encode();js+=b' '*((-len(js))%4)
        binary+=b'\0'*((-len(binary))%4)
        glb=struct.pack('<III',0x46546c67,2,12+8+len(js)+8+len(binary))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(binary),0x004e4942)+binary
        (ROOT/(name+'.glb')).write_bytes(glb)
        return {'id':name,'file':name+'.glb','triangles':sum(len(v)//3 for v in self.groups.values())}


def build():
    ROOT.mkdir(parents=True,exist_ok=True)
    records=[]
    main=Mesh();main.hall(2.4,1.15,2.4);records.append(main.save('Coastal_MainHall'))
    wing=Mesh();wing.hall(1.15,.88,1.48);records.append(wing.save('Coastal_SideHall'))
    base=Mesh()
    base.box(0,-2.3,7.6,4.3,-1.25,-.06,'darkstone')
    for row in range(7):
        for col in range(42):
            x=-7.5+(col+.5)*15/42 + (.12 if row%2 else 0)
            base.box(x,2,.17,.10,-1.25+row*.17,-1.10+row*.17,'stone' if (row+col)%4 else 'darkstone')
    base.railing(-4.35,2,True,6)
    base.railing(4.35,2,True,6)
    rng=random.Random(14036)
    for side in (-1,1):
        for i in range(14):
            x=side*rng.uniform(2.6,7.4);z=rng.uniform(2.1,7.8)
            base.ellipsoid(x,z,rng.uniform(-1.7,-.8),rng.uniform(.6,1.7),rng.uniform(.4,1.1),rng.uniform(.5,1.1),'rock',i+int(side+1)*20)
    records.append(base.save('Coastal_RockTerrace'))
    bridge=Mesh();bridge.box(0,0,1.28,3.2,-.10,0,'stone')
    # Open arch rings and spandrels: the three openings are real holes in the mesh.
    for side in (-1,1):
        x=side*1.1
        for center in (-2.1,0,2.1):
            for i in range(16):
                a=math.pi*i/16;b=math.pi*(i+1)/16
                za=center+.85*math.cos(a);zb=center+.85*math.cos(b)
                ya=-1.60+.95*math.sin(a);yb=-1.60+.95*math.sin(b)
                for xx in (x-.12,x+.12):
                    bridge.quad((xx,ya,za),(xx,yb,zb),(xx,-.1,zb),(xx,-.1,za),'stone')
                bridge.quad((x-.12,ya,za),(x+.12,ya,za),(x+.12,yb,zb),(x-.12,yb,zb),'darkstone')
        for z in (-3.15,-1.05,1.05,3.15): bridge.box(x,z,.16,.18,-1.95,-.1,'darkstone')
        bridge.railing(x,0,False,6.4)
    # Split at the slope break before grading. A single long deck triangle otherwise
    # interpolates the entrance drop across the entire bridge.
    graded=Mesh()
    for mat,vertices in bridge.groups.items():
        for i in range(0,len(vertices),3):
            polygons = [[v[:3] for v in vertices[i:i+3]]]
            for cut in (2.2, 3.2):
                pieces = []
                for polygon in polygons:
                    if not min(p[2] for p in polygon) < cut < max(p[2] for p in polygon):
                        pieces.append(polygon)
                        continue
                    low, high = [], []
                    for a, b in zip(polygon, polygon[1:] + polygon[:1]):
                        if a[2] <= cut:
                            low.append(a)
                        if a[2] >= cut:
                            high.append(a)
                        if (a[2] - cut) * (b[2] - cut) < 0:
                            t = (cut - a[2]) / (b[2] - a[2])
                            edge = (a[0]+t*(b[0]-a[0]), a[1]+t*(b[1]-a[1]), cut)
                            low.append(edge)
                            high.append(edge)
                    pieces.extend((low, high))
                polygons = pieces
            for polygon in polygons:
                points = [(x, y-1.5*max(0,min(1,z-2.2)), z) for x,y,z in polygon]
                for j in range(1, len(points)-1):
                    graded.tri(points[0], points[j], points[j+1], mat)
    records.append(graded.save('Coastal_ThreeArchBridge'))
    pagoda=Mesh();pagoda.box(0,0,.5,.5,0,.23,'ivory')
    for i in range(5):
        w=.39-i*.045;y=.23+i*.38
        pagoda.box(0,0,w*.65,w*.65,y,y+.26,'ivory')
        pagoda.box(0,0,w,w,y+.26,y+.33,'stone')
    pagoda.box(0,0,.035,.035,2.1,2.65,'gold');records.append(pagoda.save('Coastal_StonePagoda'))
    statue=Mesh();statue.box(0,0,.65,.6,0,.2,'stone');statue.box(0,0,.5,.45,.2,.4,'ivory')
    statue.ellipsoid(0,0,1.35,.28,.96,.22,'ivory')
    statue.ellipsoid(0,0,2.44,.23,.29,.22,'ivory')
    statue.ellipsoid(0,0,2.74,.1,.12,.1,'ivory')
    for x in (-.33,.33): statue.ellipsoid(x,.03,1.57,.12,.52,.12,'ivory')
    for i in range(7): statue.box((i-3)*.065,.225,.012,.012,.43,1.8-abs(i-3)*.1,'stone')
    records.append(statue.save('Coastal_StandingBuddha'))
    (ROOT/'manifest.json').write_text(json.dumps({'schema_version':1,'site':[12,36],'scale':1,'assets':records},indent=2)+'\n',encoding='utf-8')
    print(json.dumps(records,indent=2))


if __name__=='__main__':
    build()
