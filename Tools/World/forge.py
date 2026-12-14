"""Generate the modular masonry, plants and tileable PBR maps used by the abbey.

Run this and tracery.py with Python 3, NumPy and Pillow, then use the Unreal commandlet in bake.py.
Coordinates are in centimetres (Z up). All objects and noises use fixed seeds.
"""
from pathlib import Path
from math import cos, sin, sqrt, pi, tau
import os
import random as r

import numpy as np
from PIL import Image

OUT = Path(os.environ.get("MVZ_FORGE", "/private/tmp/mvz-sanctuary"))
OUT.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(576)
r.seed(427)


def noise(n, f, height=None):
    """Toroidal grid of interpolated random values in [-1,1]."""
    m = height or f
    a = rng.uniform(-1, 1, (m, f)).astype('f')
    def axis(k):
        t = np.arange(n, dtype='f') * k/n
        i = t.astype(int)
        v = t-i
        return i, (i+1) % k, np.float32(v*v*(3-2*v))
    x, X, dx = axis(f)
    y, Y, dy = axis(m)
    s = a[:,x] + (a[:,X] - a[:,x])*dx
    return s[y] + (s[Y]-s[y])*dy[:,None]


def sat(v):
    return np.clip(v, 0, 1)


def maps(name, courses=None):
    n = 1024
    y, x = np.indices((n,n), dtype='f')/n
    large = noise(n,4)
    damp = noise(n, 6)+.5*noise(n,15)+.25*noise(n,30)
    granular = noise(n,24)+.65*noise(n,48)+.45*noise(n,104)+.25*noise(n,211)
    grain = noise(n,320)*.6 + noise(n,n)*.65
    streak = noise(n,27,6)*.6+noise(n,70,12)*.4
    grainy = granular*.5+grain*.25+noise(n,54)*.35
    wet = sat((damp+.18)*1.45)
    gouge = sat((abs(.3*grainy+large+.36*streak+.12*grain)-.8)*3.)
    joint = np.ones_like(x)
    tile = 0.
    if courses:
        w, h = courses
        u = x + .0013*grainy + .0007*grain + noise(n,9)*.002
        v = y + .0017*grainy + .0006*grain + noise(n,8)*.0015
        row = np.floor(v*h).astype(int)%h
        q = rng.uniform(0,1.0, h)[row]
        col = np.floor(u*w+q).astype(int)%w
        U, V = abs((u*w+q)%1-.5)/w, abs((v*h)%1-.5)/h
        a, b = 0.5/w-U, 0.5/h-V
        # A rounded, chipped chamfer and dark grout around every stone.
        edge = np.minimum(a,b) - .003*gouge - sat(1.45-(a+b)*58)*.006
        joint = sat((edge-.001)*110)**.62
        tile = rng.uniform(-.13,.14,(h,w))[row,col]
    lum = .79 + .1*large + .08*granular + .06*grain + .07*streak + tile - .15*gouge
    lum *= (.28+.72*joint)*(1.-wet*.16)
    moss = sat((noise(n,9)+grainy*.8+grain*.37-.55)*1.5)
    roughness = sat(.55 + grainy*.09 + .08*grain -.42*wet*joint+.12*moss)
    pixels = np.stack([lum*(1.015-.20*moss), lum*(.994-.055*moss), lum*(.975-.26*moss), roughness], axis=-1)
    Image.fromarray((sat(pixels)*255).astype('uint8')).save(OUT/f'T_{name}.png')
    height = .7*granular + .28*grain + .53*streak - .53*gouge + .85*large + 3.8*joint
    a, b = np.roll(height,1,1)-np.roll(height,-1,1), np.roll(height,1,0)-np.roll(height,-1,0)
    normal = np.stack((a, b, np.ones_like(a)*4.2), axis=-1)
    normal /= np.linalg.norm(normal,axis=-1,keepdims=True)
    Image.fromarray(((normal*.5+.5)*255).astype('uint8')).save(OUT/f'T_{name}N.png')


def skies():
    # R: mottled cloud density, G: turbulent filaments, B: stars and pinpoints
    n = 1024
    cloud = sum(noise(n,2**i)*(.61**(i-2)) for i in range(2,10))
    plume = sum(noise(n,2**i)*(.63**(i-3)) for i in range(3,10))
    stars = rng.uniform(0, 1, (n,n))
    stars = sat((stars-.996)*250)**3
    channels = [sat(.52+cloud*.27), sat(.5+plume*.3), stars]
    Image.fromarray((np.stack(channels,-1)*255).astype('uint8')).save(OUT/'T_Nimbus.png')


class Mesh:
    """Small OBJ writer with planar projection and disconnected, sharp face normals."""
    def __init__(self):
        self.lines, self.i = [], 0

    def face(self, *verts, uv=None, tile=155):
        v = np.array(verts,dtype=float)
        n = np.cross(v[1]-v[0],v[2]-v[0])
        if np.linalg.norm(n)<1e-5:
            return
        n /= np.linalg.norm(n)
        if uv is None:
            k = abs(n).argmax()
            uv = np.delete(v,k,axis=1) / tile
            uv[:,1] *= -1
        ids = []
        for (x,y,z), (s,t) in zip(v,uv):
            self.i+=1
            self.lines.append(f'v {x:.4f} {y:.4f} {z:.4f}\nvt {s:.6f} {1-t:.6f}\nvn {n[0]:.5f} {n[1]:.5f} {n[2]:.5f}')
            ids.append(f'{self.i}/{self.i}/{self.i}')
        self.lines.append('f '+' '.join(ids))

    def export(self, name):
        (OUT/f'SM_{name}.obj').write_text(f'o SM_{name}\n'+'\n'.join(self.lines)+'\n')

    def sections(self, rings, ends=True, tile=155):
        if ends:
            self.face(*reversed(rings[0]),tile=tile)
            self.face(*rings[-1],tile=tile)
        for lower, upper in zip(rings,rings[1:]):
            for i in range(len(lower)):
                self.face(lower[i-1],lower[i],upper[i],upper[i-1],tile=tile)

    def lathe(self, profile, sides=12, center=(0,0), offset=0):
        self.sections([[(center[0]+radius*cos(i*tau/sides+offset),center[1]+radius*sin(i*tau/sides+offset),z)
                        for i in range(sides)] for z,radius in profile])

    def block(self, pos, size, bevel=1.5, chip=0, tile=155):
        x,y,z = pos
        w,h,l = (k*.5 for k in size)
        def ring(b,k):
            a,c = w-b,h-b
            f = max(0.35,bevel*1.35-b)
            p = [(a-f,c),(-a+f,c),(-a,c-f),(-a,-c+f),(-a+f,-c),(a-f,-c),(a,-c+f),(a,c-f)]
            return [(x+u+r.uniform(-chip,chip),y+v+r.uniform(-chip,chip),z+k) for u,v in p]
        self.sections([ring(bevel,-l),ring(0,-l+bevel),ring(0,l-bevel),ring(bevel,l)],tile=tile)

    def stick(self, p, q, ra, rb, sides=7):
        a,b = np.array(p),np.array(q)
        d = (b-a)/np.linalg.norm(b-a)
        j = np.cross(d, np.array((0,0,1)) if abs(d[2])<.9 else np.array((0,1,0)))
        j /= np.linalg.norm(j)
        k = np.cross(d,j)
        self.sections([[v+s*(cos(t*tau/sides)*j+sin(t*tau/sides)*k) for t in range(sides)]
                       for v,s in [(a,ra),(b,rb)]])


def stonework():
    for name,b,c in [('Block',3,1.1),('Moulding',1.25,0),('Slab',5,1.5)]:
        m=Mesh()
        m.block((0,0,0),(100,100,100),b,c)
        m.export(name)
    m=Mesh()
    for i in range(10):
        for j in range(9):
            x,y = i*640-3200,j*600-2700
            m.face((x,y,0),(x+640,y,0),(x+640,y+600,0),(x,y+600,0),tile=565)
    m.export("Pavement")
    m=Mesh()
    # Quatrefoil pier: shaft, abacus, torus bands and clustered colonnettes.
    m.lathe([(0,90),(27,90),(34,80),(38,80),(43,84),(55,84),(60,66),(73,54),(470,52),(478,62),(490,62),
             (496,54),(512,75),(524,76),(531,92),(544,92),(550,88)],12)
    for t in range(8):
        point=(51*cos(t*pi/4),51*sin(t*pi/4))
        m.lathe([(63,17),(70,20),(76,20),(84,14),(455,13),(461,18),(471,18),(476,14),(506,22),(514,23)],8,point)
    m.export("Pier")
    m=Mesh()
    # A segmented pointed vault. Arch spring points are 800 cm apart.
    for sign in (-1,1):
        for i in range(15):
            t0,t1 = (i+.012)*pi/45, (i+.988)*pi/45
            for depth, inner, outer in [(65,800,875),(81,788,806),(73,817,830),(81,858,883)]:
                rings=[]
                for t in (t0,t1):
                    ring=[(sign*(rad*cos(t)-400),z,rad*sin(t)) for rad,z in
                          [(inner,-depth),(outer,-depth),(outer,depth),(inner,depth)]]
                    rings.append(ring if sign==1 else ring[::-1])
                m.sections(rings)
    m.export("Lancet")
    m=Mesh()
    # Square-to-octagonal broach spire with multiple breaks in the silhouette.
    for i in range(4):
        t = pi/4+i*pi/2
        p = (58*cos(t),58*sin(t))
        m.lathe([(0,14),(35,15),(41,19),(45,19),(50,13),(148,1)],6,p)
    m.lathe([(0,65),(16,65),(22,49),(52,46),(59,55),(69,55),(73,46),(105,30),(109,36),(114,36),
             (172,10),(178,14),(184,14),(195,7),(250,.85)],8)
    m.export("Pinnacle")
    m=Mesh()
    # Radial wheel tracery in its own local XY plane.
    for thick,center,rad in [(10,(0,0),125),(5,(0,0),112),(7,(0,0),30)]+[
            (5,(71*cos(t*pi/4),71*sin(t*pi/4)),33) for t in range(8)]:
        for i in range(24):
            rings=[]
            for theta in (i*tau/24,(i+1)*tau/24):
                rings.append([(center[0]+q*cos(theta),center[1]+q*sin(theta),z) for q,z in
                              [(rad-thick,-9),(rad-thick,9),(rad+thick,9),(rad+thick,-9)]])
            m.sections(rings,False)
    for i in range(8):
        t=(i+.5)*pi/4
        m.stick((27*cos(t),27*sin(t),0),(118*cos(t),118*sin(t),0),6,9)
    m.export("Rose")
    m=Mesh()
    m.lathe([(0,30),(12,30),(17,26),(24,26),(30,14),(53,13),(62,25),(65,25),(70,28),(77,22),
             (84,37),(103,51),(109,54),(115,54),(115,45),(104,43),(92,31)],10)
    for t in range(10):
        a = t*tau/10
        m.stick((38*cos(a),38*sin(a),89),(61*cos(a),61*sin(a),143),6,1,5)
    m.export("Censer")
    m=Mesh()
    # A gothic grave marker with a shouldered point and inset frame.
    m.block((0,0,8),(80,40,16),2)
    m.block((0,0,20),(69,28,12),2)
    m.block((0,0,60),(56,21,76),2)
    m.block((0,0,102),(66,28,10),2)
    m.lathe([(107,38),(121,35),(124,37),(128,32),(160,.8)],4,offset=pi/4)
    for s in (-1,1):
        m.block((19*s,0,61),(7,28,70),1)
    m.export("Stela")
    m=Mesh()
    for i in range(9):
        x = i*26-104
        m.lathe([(0,2.1),(132,2.1),(138,4),(143,3),(147,6),(164,.5)],5,(x,0))
    for z in (38,113):
        m.block((0,0,z),(234,6,6),.5)
    m.export("Pale")
    m=Mesh()
    for t in (0,pi/3,pi*2/3):
        q = (50*cos(t),50*sin(t))
        m.face((-q[0],-q[1],0),(q[0],q[1],0),(q[0],q[1],150),(-q[0],-q[1],150),
               uv=[(0,0),(1,0),(1,1),(0,1)])
    m.export("Fire")


def foliage():
    m=Mesh()
    def branch(a, v, radius, depth):
        length = np.linalg.norm(v)
        axis = v / length
        t = r.uniform(0,tau)
        turn = np.cross(axis, np.array([cos(t),sin(t),r.uniform(-.15,.85)]))
        turn /= np.linalg.norm(turn)
        curve = np.cross(axis,turn)
        b = a + v
        if not depth:
            m.stick(a,b,radius,.14,3)
            return
        end = radius*.71
        # A crook in each large limb and a much finer, drooping canopy.
        if depth>=3:
            elbow=(a+b)*.5+turn*length*.12
            m.stick(a,elbow,radius,radius*.86,7)
            m.stick(elbow,b,radius*.87,end,6)
        else:
            m.stick(a,b,radius,end,4)
        for side in (-1,1):
            v2 = axis + turn*side*r.uniform(.25,.91) + curve*r.uniform(-.37,.37)
            v2[2] += .34 if depth>=3 else -.12
            v2 = v2/np.linalg.norm(v2)*length*r.uniform(.59,.84)
            branch(b,v2,radius*(.50 if side<0 else .65),depth-1)
    a=np.array([0.,0.,-13.])
    for i in range(8):
        b=a+np.array([r.uniform(-21,21),r.uniform(-19,19),r.uniform(49,78)])
        m.stick(a,b,43-i*4.9,39-i*4.9,10)
        if i==0:
            for j in range(9):
                t = j*tau/9
                p = (70*cos(t),70*sin(t),20)
                m.stick((0,0,77),p,23,13)
                m.stick(p,(130*cos(t+.28),130*sin(t+.28),-7),14,4)
        elif i>=2:
            for j in range(2 if i<6 else 1):
                t=i*2.15+j*2.67
                d=168-18*i
                branch(b,np.array([d*cos(t),d*sin(t),r.uniform(47,98)+3*i]),22-2.1*i,5)
        a=b
    m.export("Yew")
    m=Mesh()
    for i in range(37):
        t = r.uniform(0,tau)
        x,y = r.uniform(-38,38),r.uniform(-32,32)
        h = r.uniform(20,82)
        s = r.uniform(1.3,3.8)
        p,q=cos(t)*s,sin(t)*s
        a,b=(x+p,y+q,-2),(x-p,y-q,-2)
        c,d=(x+q*3-.65*p,y-p*3-.65*q,h*.65),(x+q*3+.65*p,y-p*3+.65*q,h*.65)
        m.face(a,b,c,d)
        m.face(d,c,(x+q*8,y-p*8,h))
    m.export("Sedge")
    m=Mesh()
    for i in range(10):
        x,y=r.uniform(-36,36),r.uniform(-36,36)
        h = r.uniform(5,18)
        u=r.uniform(0,tau)
        a,b=h*cos(u),h*sin(u)
        m.face((x,y,0),(x-.25*b+.27*a,y+.25*a+.27*b,2),(x+a,y+b,1),
               (x+.23*b+.35*a,y-.23*a+.35*b,.5))
    m.export("Leaves")
    m=Mesh()
    for j in range(7):
        x,y = r.uniform(-65,65),r.uniform(-40,40)
        w,h,l = r.uniform(6,23),r.uniform(5,16),r.uniform(6,19)
        m.block((x,y,.27*l),(w,h,l),.7,1.2)
    m.export("Scree")


if __name__=="__main__":
    maps("Grit")
    maps("Ashlar",(4,7))
    maps("Paving",(6,9))
    skies()
    stonework()
    foliage()
