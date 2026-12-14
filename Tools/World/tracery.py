"""Architectural cut-outs and astronomical brass instrument, in centimetres."""
from math import cos, sin, sqrt, pi, tau
import random as r

from forge import Mesh


def band(m,cx,z,R,width,depth,steps=48):
    for i in range(steps):
        rings=[]
        for t in (tau*i/steps,tau*(i+1)/steps):
            rings.append([(cx+r*cos(t),y,z+r*sin(t)) for r,y in
                         [(R-width,-depth),(R+width,-depth),(R+width,depth),(R-width,depth)]])
        m.sections(rings,False)


def wall(m, x1, x2, a,b,h,k, d=32):
    """Trapezoid between jambs, extruded perpendicular to the window."""
    if abs(h-a)<.01 or abs(k-b)<.01:
        return
    m.sections([[(x,y,z) for y,z in [(-d,lo),(d,lo),(d,hi),(-d,hi)]] for x,lo,hi in
                [(x1,a,h),(x2,b,k)]])


def lancet(m,x,z,w,spring,cap,depth,trim=6):
    for i in range(24):
        p,q = (i-12)/12,(i-11)/12
        h,k = [spring+w*sqrt(4-(1+abs(j))**2) for j in (p,q)]
        a,b = x+p*w,x+q*w
        wall(m,a,b,h,k,cap,cap,depth)
        wall(m,a,b,h-1,k-1,h+trim,k+trim,depth+6)
    for s in (-1,1):
        m.block((x+s*(w+trim*.5),0,(z+spring)*.5),(trim+1,2*depth+12,spring-z),1.2)


def windows():
    m=Mesh()
    # Open tracery beneath an oculus, with tightly fitted ashlar spandrels.
    for sign in (-1,1):
        m.block((sign*363,0,466),(83,131,932),5)
        m.block((sign*310,0,298),(26,88,596),3)
    for x in (-235,-122,0,122,235):
        lancet(m,x,0,48,363 if x==0 else 393,492,41,7)
    for x in (-178,-61,61,178):
        m.block((x,0,243),(22,83,486),2)
        m.block((x,0,358),(36,99,16),2)
    for i in range(44):
        t1,t2 = -pi/2+i*pi/44,-pi/2+(i+1)*pi/44
        x,y = 295*sin(t1),295*sin(t2)
        h,k = 295*cos(t1),295*cos(t2)
        wall(m,x,y,492,492,820-h,820-k,42)
        wall(m,x,y,820+h,820+k,1150,1150,42)
    for sign in (-1,1):
        m.block((sign*335,0,810),(81,85,680),2.1)
    for radius,trim,depth in [(296,23,56),(324,6,54),(272,8,50),(283,5,61),(42,8,33),(27,4,36)]:
        band(m,0,820,radius,trim,depth,80 if radius>50 else 24)
    for i in range(12):
        t=(i+.5)*tau/12
        c,s=cos(t),sin(t)
        x,z=211*c,820+211*s
        # Cinquefoils terminate the rays.
        for j in range(5):
            phi=t+j*tau/5
            band(m,x+28*cos(phi),z+28*sin(phi),19,3.8,14,12)
        a=t+pi/12
        m.stick((39*cos(a),0,820+39*sin(a)),(273*cos(a),0,820+273*sin(a)),6,13)
        for side in (-1,1):
            m.stick((155*c,0,820+155*s),(x-side*35*s,0,z+side*35*c),4,7)
    for sign in (-1,1):
        lancet(m,sign*46,1150,37,1240,1310,34)
        for i in range(10):
            x = sign*(98+28*i)
            height = 172-17*i
            m.block((x,0,1150+.5*height),(28,79,height),1)
        m.stick((0,0,1410),(411*sign,0,1111),17,20,6)
    m.block((0,0,1227),(16,69,154),2)
    wall(m,-95,95,1310,1310,1338,1338,35)
    wall(m,-95,0,1338,1338,1340,1406,35)
    wall(m,0,95,1338,1338,1406,1340,35)
    m.export("Gable")
    m=Mesh()
    for x in (-106,106):
        lancet(m,x,0,81,230,407,38,10)
        lancet(m,x,452,81,690,860,38,10)
    m.block((0,0,431),(414,116,54),4)
    for x in (-205,0,205):
        m.block((x,0,424),(47,94,848),3)
    m.export("Cloister")
    m=Mesh()
    # Spandrel filling the arch to its apex. The openings stay completely clear.
    for i in range(32):
        p,q=(i-16)/16,(i-15)/16
        h,k=[sqrt(800**2-(400+abs(j)*400)**2) for j in (p,q)]
        wall(m,p*400,q*400,h,k,729,729,34)
    m.export("Spandrel")


def censer():
    m=Mesh()
    m.lathe([(0,41),(5,42),(8,34),(14,31),(18,39),(22,41)],12)
    m.lathe([(43,57),(48,57),(52,59),(54,53),(48,52)],12)
    for i in range(12):
        t=i*tau/12
        a,b=cos(t),sin(t)
        m.stick((38*a,38*b,20),(55*a,55*b,48),3.7,4.7,6)
        for sign in (-1,1):
            m.stick((38*a,38*b,20),(50*cos(t+sign*pi/12),50*sin(t+sign*pi/12),46),1.9,1.9,5)
    m.export("Brazier")
    m=Mesh()
    m.block((0,0,9),(249,125,18),2.5)
    m.block((0,0,23),(230,109,14),2.3)
    m.block((0,0,56),(213,89,61),3)
    m.block((0,0,89),(242,114,11),2.2)
    m.block((0,0,97),(225,105,6),1.5)
    m.block((0,0,105),(211,98,11),2)
    m.block((0,0,113),(177,73,9),2.7)
    for x in range(-96,97,48):
        m.block((x,0,54),(9,102,57),1.4)
    for s in (-1,1):
        for x in range(-72,73,48):
            for d in (-1,1):
                m.stick((x+19*d,s*45,60),(x,s*45,81),4,2.4,6)
    m.export("Bier")


def astrolabe():
    m=Mesh()
    def point(r,a):
        return r*cos(a),r*sin(a)
    def line(p,q,w,k=None,z=.5):
        x,y=p
        u,v=q
        length=max(.001,sqrt((x-u)**2+(y-v)**2))
        a,b=(v-y)/length/2.,(x-u)/length/2.
        h=w if k is None else k
        m.face((x+a*w,y+b*w,z),(u+a*h,v+b*h,z),(u-a*h,v-b*h,z),(x-a*w,y-b*w,z))
    def ring(x,y,r,width,n=128,z=.5):
        for i in range(n):
            t,q=i*tau/n,(i+1)*tau/n
            line((x+r*cos(t),y+r*sin(t)),(x+r*cos(q),y+r*sin(q)),width,z=z)
    for radius,width in [(682,3),(671,6),(649,2),(551,5),(539,1.8),(174,4),(160,9),(147,3),
                         (110,3.5),(102,2),(96,1),(57,2),(45,2),(18,2)]:
        ring(0,0,radius,width)
    for i in range(240):
        t=i*tau/240
        line(point(654,t),point(668 if i%5==0 else 662,t),2.6 if i%5==0 else 1.4,z=.52)
    for i in range(12):
        a=i*tau/12
        x,y=point(601,a)
        ring(x,y,47,3,48)
        ring(x,y,41,1.6,48)
        for j in (-1,1):
            ring(x+18*cos(a)*j,y+18*sin(a)*j,17,2,24)
        for j in (-1,1):
            line(point(601,a),point(601,a+j*.048),1.4,z=.52)
        # Long rays and short curling rays alternate around the rotating disc.
        line(point(162,a),point(252,a),49,16)
        line(point(252,a),point(286,a),16,26)
        line(point(286,a),point(492,a),26,1)
        line(point(496,a),point(538,a),7,1)
        b=a+pi/12
        for j in range(30):
            def curve(k):
                t=k/30
                return point(167+289*t,b+.037*sin(t*tau*1.6))
            line(curve(j),curve(j+1),32-j,31-j,z=.51)
        line(point(18,a),point(83,a),8,1)
        for j in range(9):
            c=a+j*tau/108
            line(point(112,c),point(145,c),6,1)
    m.export("Astrolabe")


if __name__=="__main__":
    windows()
    censer()
    astrolabe()
