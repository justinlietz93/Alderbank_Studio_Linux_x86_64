"""Alderbank • the two paths. OBJ units are metres, Y up, front +Z.
Run 'python3 make_waypost.py NEW_DIRECTORY' to generate a clean working copy.
All colours are display RGB. No dependencies or external textures.
"""
import sys
from math import cos, sin, pi, hypot
from pathlib import Path

colour = {
    'endgrain':'b49567', 'sapwood':'a78359', 'heartwood':'8b6848',
    'grain':'705036','bark':'654a36', 'wetbark':'544232',
    'worn':'c9ac74','chalk':'e8d7a2','pitch':'443e32',
    'verdigris':'407471','patina':'315b55','seafoam':'769b88',
    'madder':'b4543b','madder_light':'cc7050','madder_fold':'8d412f',
    'iron':'484238', 'iron_edge':'75634a', 'copper':'ae7243',
    'brass':'ce9250', 'glass':'f8b854', 'honey':'da7736','flame':'ffe59b',
    'shale':'716f5d','slate':'646654','pebble':'9f9880',
    'moss':'737638','lichen':'949754','reed':'b1aa65','fern':'536445',
}
xyz, index, faces = [], {}, []
part = ''
def vertex(p):
    q = tuple(round(t, 6) for t in p)
    if q not in index:
        xyz.append(q)
        index[q] = len(xyz)
    return index[q]

def face(mat, pts, flip=False):
    if flip:
        pts = pts[::-1]
    ids = list(map(vertex,pts))
    for i in range(1,len(ids)-1):
        tri = ids[0], ids[i], ids[i+1]
        assert mat in colour and len(set(tri))==3
        faces.append((part,mat,tri))

def ring(x,y,z,w,d,n=6,angle=0):
    return [(x+w*cos(angle+2*pi*i/n),y,z+d*sin(angle+2*pi*i/n)) for i in range(n)]

def skin(low,high,mat):
    for i in range(len(low)):
        j=(i+1)%len(low)
        face(mat if isinstance(mat,str) else mat[i%len(mat)], [low[i],high[i],high[j],low[j]])

def solid(low,high,mat,top,base='wetbark'):
    skin(low,high,mat)
    face(top,high,True)
    face(base,low)

def box(x,y,z,w,h,d,mat,top):
    def row(dy):
        return [(x+w*dx,y+dy*h,z+d*dz) for dx,dz in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]]
    solid(row(-.5),row(.5),mat,top)

def stroke(points, z, depth, paint, edge=None):
    """Counterclockwise shape in the plane of the sign."""
    low = [(x,y,z-depth/2) for x,y in points]
    high = [(x,y,z+depth/2) for x,y in points]
    if depth:
        skin(high,low,edge or paint)
        face(paint,low,True)
    face(paint,high)

def stud(x,y,z,r):
    stroke([(x+r*cos(i*pi/3),y+r*sin(i*pi/3)) for i in range(6)], z,.012,'iron','iron_edge')
    stroke([(x-r*.65,y),(x+r*.48,y+r*.48),(x+r*.18,y+r*.68),(x-r*.60,y+r*.48)], z+.007,0,'endgrain')

part = 'Oak'
def chamfer(x,y,w,d,c=.021):
    a,b = w/2,d/2
    return [(x+dx,y,dz) for dx,dz in [(-a,-b+c),(-a+c,-b),(a-c,-b),(a,-b+c),
                                       (a,b-c),(a-c,b),(-a+c,b),(-a,b-c)]]
wood = ['bark','heartwood','grain','grain','endgrain','sapwood','heartwood','heartwood']
foot = chamfer(0,0,.205,.189)
joint = chamfer(-.008,.606,.18,.164)
crown = chamfer(.016,1.963,.165,.155)
skin(foot,joint,[['wetbark','grain','bark'][i%3] for i in range(8)])
skin(joint,crown,wood)
face('wetbark',foot)
face('endgrain',crown,True)
# Long tapered checks and cuts.
for x,y,h,w,m in [(-.054,.624,.30,.011,'endgrain'),(.020,.71,.19,.008,'grain'),
                    (-.032,1.211,.26,.012,'grain'),(.034,1.27,.16,.012,'endgrain')]:
    stroke([(x,y),(x+w,y+.03),(x+w*.7,y+h),(x-.004,y+h*.6)],.084,0,m)
solid(chamfer(.014,1.919,.192,.186),chamfer(.014,1.958,.192,.186),'iron','iron_edge')
solid(chamfer(.014,1.958,.242,.232),chamfer(.014,1.979,.242,.232),'bark','endgrain')
solid(chamfer(.014,1.979,.242,.232),chamfer(.014,2.048,.113,.096,.015),wood,'endgrain')
solid(chamfer(-.007,.373,.204,.19),chamfer(-.007,.421,.204,.19),'iron','iron_edge')
stud(.008,.398,.098,.015)
part='Lantern_bracket'
box(.329,1.861,0,.88,.094,.114,['grain','sapwood','heartwood','bark'],'endgrain')
stroke([(.078,1.488),(.382,1.82),(.285,1.82),(.078,1.596)],0,.089,'heartwood','grain')
stroke([(.098,1.765),(.247,1.799),(.098,1.797)],.059,0,'bark')
stroke([(.354,1.844),(.722,1.825),(.707,1.842)],.059,0,'grain')
for x in [.555,.626]:
    box(x,1.86,0,.025,.112,.132,'iron','iron_edge')
stud(.318,1.856,.061,.018)

def hoop(x,y,z,r,thickness,n=10):
    inner, outer = r-thickness/2,r+thickness/2
    rows = []
    for t in [-.5,.5]:
        for radius in [inner,outer]:
            rows.append([(x+radius*cos(i*2*pi/n),y+radius*sin(i*2*pi/n),z+t*thickness) for i in range(n)])
    a,b,c,d=rows
    skin(b,a,'iron')
    skin(c,d,'iron')
    skin(a,c,'iron')
    skin(d,b,'iron_edge')

part='Lantern'
lx=.591
hoop(lx,1.756,0,.076,.018)
box(lx,1.682,0,.05,.055,.048,'iron','iron_edge')
def lamp(y,r):
    return ring(lx,y,0,r,r,6)
solid(lamp(1.581,.198),lamp(1.67,.060),['patina','verdigris','iron_edge','patina','verdigris','iron_edge'],'brass')
solid(lamp(1.562,.197),lamp(1.583,.198),'iron','copper','iron')
solid(lamp(1.316,.113),lamp(1.563,.157),['glass','flame','glass','glass','flame','glass'],'honey','honey')
solid(lamp(1.276,.141),lamp(1.321,.141),'iron','brass','iron_edge')
solid(lamp(1.221,.045),lamp(1.277,.142),'copper','iron','iron')
for i in range(6):
    angle=i*pi/3
    post=lambda y,r:ring(lx+r*cos(angle),y,r*sin(angle),.014,.014,4,angle)
    skin(post(1.31,.119),post(1.569,.162),'iron')
# Thin brass belt.
skin(lamp(1.368,.135),lamp(1.383,.138),'brass')

def sign(y,side,rise,finish,light,dark,symbol):
    global part
    part='Path_'+symbol
    def plane(p):
        u,v=p
        return side*u, y+v+u*rise
    def outline(points, z, mat, depth=0, edge=None):
        stroke([plane(p) for p in (points if side>0 else points[::-1])],z,depth,mat,edge)
    outline([(-.186,-.106),(.670,-.126),(.861,.0),(.666,.136),(-.16,.117),(-.203,.08)],
            .102,finish,.069,dark)
    outline([(-.197,.083),(.65,.093),(.666,.136),(-.16,.117)],.1375,light)
    outline([(-.186,-.106),(.670,-.126),(.714,-.097),(-.184,-.093)],.1378,dark)
    outline([(-.16,-.05),(.24,-.089),(-.125,-.068)],.138,dark)
    outline([(.346,.05),(.634,.082),(.450,.076)],.138,light)
    outline([(.242,-.024),(.634,-.024),(.634,.008),(.231,.006)],.139,'chalk')
    outline([(.546,-.076),(.654,-.008),(.518,.059)],.140,'chalk')
    if symbol=='Hearth':
        outline([(.093,-.056),(.195,-.056),(.195,.003),(.144,.047),(.093,.004)],.139,'chalk')
        outline([(.125,-.057),(.158,-.057),(.158,-.019),(.125,-.019)],.141,dark)
        outline([(.065,-.005),(.143,.071),(.165,.053),(.081,-.014)],.140,'chalk')
        outline([(.141,.069),(.154,.061),(.22,-.006),(.202,-.017)],.140,'chalk')
    else:
        for h in [-.042,.013]:
            outline([(.073,h),(.116,h+.031),(.144,h+.027),(.083,h-.016)],.139,'chalk')
            outline([(.116,h+.031),(.175,h+.001),(.175,h-.02),(.125,h+.007)],.139,'chalk')
            outline([(.175,h-.02),(.221,h+.013),(.213,h+.028),(.175,h+.001)],.139,'chalk')
    for u,v in [(-.02,.053),(.012,-.043)]:
        x,t=plane((u,v))
        stud(x,t,.141,.021)

sign(1.608,-1,.079,'verdigris','seafoam','patina','River')
sign(1.02,1,-.052,'madder','madder_light','madder_fold','Hearth')

part='Sash'
for y,r,m in [(.803,.209,'madder_fold'),(.84,.216,'madder'),(.874,.219,'madder_light')]:
    skin(chamfer(0,y,r,r*.9),chamfer(0,y+.034,r-.003,r*.90),m)
# Two ribbon ends sewn into the knot. Lift the ends away from the wood.
for points,colours in [
    ([(-.065,.877,.1),(-.095,.829,.165),(-.185,.77,.195),(-.210,.656,.173),(-.284,.555,.201)],
      ['madder_fold','madder','madder_light','madder']),
    ([(-.060,.878,.097),(-.159,.862,.094),(-.242,.866,.117),(-.359,.794,.136),(-.408,.805,.165)],
      ['madder','madder_light','madder','madder_fold'])]:
    strips = []
    for i,(x,y,z) in enumerate(points):
        prev, nxt = points[max(0,i-1)], points[min(len(points)-1,i+1)]
        dx, dy = nxt[0]-prev[0], nxt[1]-prev[1]
        length = hypot(dx,dy)
        r = .031 if i<4 else .018
        strips.append([(x+dy*r/length,y-dx*r/length,z-.017),
                       (x,y,z+.009),
                       (x-dy*r/length,y+dx*r/length,z-.01)])
    for i,(a,b) in enumerate(zip(strips,strips[1:])):
        face(colours[i],[a[0],b[0],b[1],a[1]])
        face('madder_fold',[a[1],b[1],b[2],a[2]])
solid(ring(-.068,.825,.103,.05,.052,5),ring(-.062,.902,.11,.052,.049,5),
      ['madder','madder_light','madder_fold'],'madder_light')

part='Moss_and_riverstone'
for j,(x,z,w,d,h,moss) in enumerate([(-.214,-.06,.205,.147,.256,1),(.136,.09,.188,.127,.128,1),
                                  (-.063,.19,.175,.14,.212,0),(.102,-.147,.185,.106,.217,0),
                                  (.289,-.05,.105,.089,.087,1),(-.29,.205,.104,.071,.084,0),
                                  (.254,.226,.066,.044,.056,0)]):
    a=j*1.37
    base=ring(x,0,z,w,d,5,a)
    middle=ring(x,h*.66,z,w*.95,d*.84,5,a+.21)
    top=ring(x-.019,h,z,w*.55,d*.51,5,a+.18)
    skin(base,middle,['slate','shale','slate','shale','slate'])
    skin(middle,top,['moss','moss','lichen','shale','moss'] if moss else ['shale','pebble','slate','pebble','shale'])
    face('lichen' if moss else 'pebble',top,True)
    face('slate',base)

for j,(x,z) in enumerate([(-.292,-.164),(-.18,.15),(.117,.235),(.296,-.135)]):
    for i in range(5):
        a=i*2.4+j
        dx,dz=cos(a),sin(a)
        h=.134+.047*cos(i*2.1)+.058*(j%2)
        r=.089+.048*sin(i*1.27)
        p=(x+dx*.044,h*.62,z+dz*.044)
        face(['moss','reed','fern','lichen'][i%4],[(x+dx*.03,.008,z+dz*.03),(p[0]+dz*.018,p[1],p[2]-dx*.018),
                                                       (x+dx*r,h,z+dz*r),(p[0]-dz*.018,p[1],p[2]+dx*.018)])

def build(dest):
    dest.mkdir(exist_ok=True,parents=True)
    obj=['# Alderbank    /    The two paths    /    metres, Y up, +Z front', 'mtllib waypost.mtl']
    for p in xyz:
        obj.append('v %.6f %.6f %.6f'%p)
    obj.append('s off')
    lastpart=lastmat=None
    for name,m,tri in faces:
        if name!=lastpart:
            obj.append('g '+name)
            lastpart=name
        if m!=lastmat:
            obj.append('usemtl '+m)
            lastmat=m
        obj.append('f %d %d %d'%tri)
    mtl=['# Alderbank    /    The two paths    /    display RGB']
    for name,rgb in colour.items():
        if any(f[1]==name for f in faces):
            mtl += ['', 'newmtl '+name, 'Kd %.6f %.6f %.6f'%tuple(int(rgb[i:i+2],16)/255 for i in (0,2,4))]
    for name,data in [('waypost.obj',obj),('waypost.mtl',mtl)]:
        (dest/name).write_text('\n'.join(data)+'\n',encoding='ascii')
    print(len(xyz),'vertices,',len(faces),'triangles,',len(set(f[1] for f in faces)),'materials')
    print('height, radius:', max(p[1] for p in xyz),max(hypot(x,z) for x,y,z in xyz))

if __name__=='__main__':
    build(Path(sys.argv[1]))
