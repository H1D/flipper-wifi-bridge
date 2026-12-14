"""Flipper Zero sliding enclosure. Run with build123d 0.14, trimesh.
Physical axes X right, Y rear, Z up. Helpers take v = -Y toward the Flipper screen.
All dimensions in mm. h=0 is the plane of the bottom of the tray.
"""
from pathlib import Path
import os
import itertools
from build123d import *
import trimesh
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
for sub in ('print','step','view','check'): Path(sub).mkdir(exist_ok=True)
L=-7.35
STOP=51.35
R=53.15
H=7.95
HW=12.05
CLEAR=.22
SLOT=10.48
SIDE=SLOT-CLEAR
LIP=9.10
TOP=3.50
LEDGE=TOP+.22
PIN_X=-5.52
PIN_Z=1.78
PCB=2.30
PITCH=2.54
P9=34.19
V=2.2
CLAMP=[P9+i*PITCH for i in [1,3]]
def B(a,b,c,d,e,f):
    return Pos((a+b)/2,-(c+d)/2,(e+f)/2)*Box(b-a,d-c,f-e)
def profile(x0,x1,pts):
    return extrude(Plane.YZ.offset(x0)*Polygon(*[(-v,h) for v,h in pts],align=None),amount=x1-x0,dir=(1,0,0))
def longitudinal(v0,v1,pts):
    return extrude(Plane.XZ.offset(v0)*Polygon(*pts,align=None),amount=v1-v0,dir=(0,-1,0))
def along_v(x,h,v0,v1,r):
    return Pos(x,-(v0+v1)/2,h)*Rot(90,0,0)*Cylinder(r,v1-v0)
def world_to_local(obj):
    return Pos(0,-10.45,-33.65)*Rot(0,0,-90)*Rot(0,90,0)*obj

def board():
    return Pos(10.70,0,PCB)*Rot(0,0,90)*import_step('src/board.step')
def header():
    plastic=B(32.92,48.16,V-1.27,V+1.27,.8,3.34)
    pins=[]
    for i in range(6):
        x=P9+i*PITCH
        post=B(x-.32,x+.32,V-.32,V+.32,-5.2,3.34 if i in (1,3) else 5.14)
        plastic-=post
        pins.append(post)
    return Compound(children=[plastic,*pins])
def slot_section():
    half=[(0,6.52),(7.7,6.52),(9.25,4.97),(9.25,LEDGE),(SLOT,LEDGE),
          (SLOT,-.18),(LIP,-.18),(LIP,-4.0)]
    return half+[(-v,z) for v,z in half[:0:-1]]
def cap():
    outer=[(-HW,-1.7),(-HW,4.8),(-8.90,H),(8.90,H),(HW,4.8),(HW,-1.7),
           (11.4,-2.20),(11.03,-2.20),(LIP,-.995),(-LIP,-.995),(-9.68,-1.78),(-11.45,-1.78)]
    # Fixed section throughout the opening. The USB recess is open at the inlet.
    shell=profile(L,R,outer)
    shell=fillet(shell.edges().filter_by(Axis.X).sort_by(Axis.Z)[-2:],1.1)
    shell-=profile(L-1,STOP,slot_section())
    shell-=B(L-1,4.25,-4.92,4.92,6.40,7.02)
    # Right toe is solid under the tray, with a matching ramp on the drawer.
    shell-=B(STOP-.1,R+1,-LIP,LIP,-4,.12)
    toe=longitudinal(-9.65,9.65,[(49.57,.12),(STOP+.5,.12),(STOP+.5,2.38),(50.93,2.38),(49.57,1.02)])
    shell+=toe
    # The long rails continue right up to the end. Round the exposed right corners.
    for sign in (-1,1):
        cy=sign*(HW-1.45)
        shell-= (Pos(R-.725,cy+sign*.725,2)*Box(1.45,1.45,16) - Pos(R-1.45,cy,2)*Cylinder(1.45,18))
    # Window with a two-sided rim, and a short bridge across its width when printed on end.
    s0=Pos(12.2,0,6.40)*RectangleRounded(6.40,10.45,.52)
    s1=Pos(12.2,0,6.86)*RectangleRounded(6.40,10.45,.52)
    s2=Pos(12.2,0,H+.05)*RectangleRounded(8.68,12.73,.98)
    shell-=loft([s0,s1,s2],ruled=True)
    # Cross key. Slightly smaller exit hole for friction on the last wall.
    shell-=along_v(PIN_X,PIN_Z,-13,10.65,1.02)
    shell-=along_v(PIN_X,PIN_Z,10.55,13,.89)
    return shell

def tray():
    end=STOP-.18
    body=B(L,end,-SIDE,SIDE,0,PCB)
    # Rails have a continuous top land beyond the PCB, and flat undersides.
    body+=B(23.37,end,-SIDE,SIDE,PCB-.2,TOP)
    # Inlet plug travels with the drawer. Shoulder tabs locate the left edge of the board.
    half=[(0,6.78),(4.68,6.78),(4.68,6.30),(7.55,6.30),(9.03,4.82),(9.03,TOP),(SIDE,TOP),(SIDE,0)]
    body+=profile(L,-3.93,half+[(-v,z) for v,z in half[:0:-1]])
    for v in [-7.90,7.90]:
        body+=B(-4.2,-1.98,v-2.25,v+2.25,1.8,TOP)
    # Chamfered underside at the leading end slides onto the third, transverse, rail.
    body+=B(48.65,end,-8.8,8.8,3.2,4.45)
    body-=longitudinal(-10.8,10.8,[(48.22,-1),(52,-1),(52,2.67),(50.89,2.67),(48.22,0)])
    # Keep full-length side lands under the guides. Ease the nose at entry.
    for sign in [-1,1]:
        low,high=sorted((sign*8.98,sign*SIDE))
        body+=B(48.0,49.12,low,high,0,TOP)
    # PCB and insulated wire beds. The continuous underside is 0.64 mm thick.
    body-=B(.65,25.9,-7.72,9.91,.64,3.75)
    body-=B(21,32.15,-7.72,-3.60,.64,3.80)
    body-=B(21,31.70,2.63,9.22,.64,3.80)
    body-=B(24.9,31.84,-4.6,4.6,.64,3.80)
    body-=B(29,48.50,4.69,9.22,2.2,3.85)
    body-=B(29,48.50,-8.60,-.28,2.2,3.85)
    # Broad bearing lands under the PCB beyond the solder pads.
    body+=B(12.1,24.5,8.92,SIDE,.61,PCB)
    body+=B(20.8,24.15,-3.35,2.75,.61,PCB)
    body+=B(23.37,24.15,-3.35,2.75,PCB-.08,TOP)
    # Plate carrying the 1x6 header. Only six pin holes go through the floor.
    body-=B(31.7,48.59,-.34,4.72,3.34,4.3)
    body-=B(32.77,48.31,V-1.42,V+1.42,.80,3.9)
    for i in range(6):
        p=P9+i*PITCH
        body-=B(p-.60,p+.60,V-.60,V+.60,-1,1.0)
    # Locating sockets for the removable keeper, fixed to the travelling tray.
    for x in CLAMP:
        body+=B(x-1.42,x+1.42,-2.17,.54,1.98,3.34)
        body-=B(x-.95,x+.95,-1.81,-.12,1.75,3.7)
    body-=along_v(PIN_X,PIN_Z,-12,12,1.075)
    return body

def keeper():
    # A single U-shaped part, printed on its flat back. Pin 11 and its wire pass between the two feet.
    bridge=B(CLAMP[0]-.78,CLAMP[1]+.78,-1.60,3.35,5.40,6.32)
    for x in CLAMP:
        bridge+=B(x-.75,x+.75,-1.60,3.35,3.43,5.50)
        bridge+=B(x-.75,x+.75,-1.60,-.32,1.98,3.7)
    return bridge
def wires():
    # Rounded paths, OD 1.50. Solder fillets and stripped ends are excluded.
    paths=[
      [(5.64,8.89,1.47),(5.64,4.05,1.47),(24,4.05,1.47),(31.1,4.05,4.35),(32.4,4.05,4.35),(34.19,V,4.35)],
      [(3.10,8.89,1.47),(3.10,-5.9,1.47),(24,-5.9,1.47),(31.1,-5.9,4.35),(39.27,-5.9,4.35),(39.27,V,4.35)],
      [(8.18,8.89,1.47),(8.18,5.95,1.47),(24,5.95,1.47),(31.1,5.95,4.35),(44.35,5.95,4.35),(44.35,V,4.35)],
      [(10.72,8.89,1.47),(10.72,7.85,1.47),(24,7.85,1.47),(31.1,7.85,4.35),(46.89,7.85,4.35),(46.89,V,4.35)]]
    result={}
    for name,p in zip(['red','black','blue','green'],paths):
        if name=='green': p=[(10.72,8.89,1.47),(11.76,7.85,1.47),*p[2:]]
        line=Polyline(*[(x,-v,z) for x,v,z in p])
        edges=list(line.edges())
        blend=[1.65]*(len(edges)-1)
        if name=='red': blend[-1]=1.20
        from math import tan,acos
        pieces=[]
        start=edges[0]@0
        for pre,post,r in zip(edges,edges[1:],blend):
            u,v=pre%1,post%0
            d=r*tan(acos(u.dot(v))/2)
            a,b=(pre@1)-d*u,(pre@1)+d*v
            assert (a-start).dot(u)>0
            pieces.extend([Edge.make_line(start,a),Edge.make_tangent_arc(a,u,b)])
            start=b
        pieces.append(Edge.make_line(start,edges[-1]@1))
        path=Wire(pieces)
        result[name]=sweep(Plane(origin=path@0,z_dir=path%0)*Circle(.75),path)
    return result

def save_print(obj,name):
    bb=obj.bounding_box()
    obj=Pos(-bb.center().X,-bb.center().Y,-bb.min.Z)*obj
    path=f'print/{name}.stl'
    export_stl(obj,path,tolerance=.012,angular_tolerance=.08)
    m=trimesh.load(path)
    print(path,m.extents,m.volume,m.is_volume,m.body_count)
    assert m.is_volume and m.body_count==1

def main():
    c,t,k=cap(),tray(),keeper()
    esp,hdr=board(),header()
    pin=along_v(PIN_X,PIN_Z,-11.80,11.80,.875)
    fz=world_to_local(import_step('src/flipper.stp'))
    parts={'sleeve':c,'tray':t,'keeper':k,'key':pin,'esp':esp,'header':hdr,**wires()}
    for n,o in parts.items():
        o.label=n
        print(n,o.is_valid,len(o.solids()),o.bounding_box())
        export_stl(o,'view/'+n+'.stl',tolerance=.018,angular_tolerance=.1)
    for n in ('esp','header'):
        for j,o in enumerate(parts[n].solids()):export_stl(o,f'view/{n}_{j}.stl')
    for a,b in itertools.combinations(parts,2):
        if 'header' in (a,b) and (a in ['green','blue','black','red'] or b in ['green','blue','black','red']): continue
        inter=parts[a]&parts[b]
        assert inter.volume<1e-6, (a,b,inter.volume,inter.bounding_box())
    for n,obj in [('sleeve',c),('tray',t),('pins',hdr)]:
        vol=(fz&obj).volume
        print(n,'vs device',vol)
        assert vol<1e-6
    for n,o in [('sleeve',c),('tray',t),('keeper',k)]:
        export_step(o,f'step/{n}.step')
    save_print(Rot(0,90,0)*c,'sleeve')
    save_print(t,'tray')
    save_print(Rot(180,0,0)*k,'keeper')
    export_step(Compound(children=list(parts.values())), 'step/module.step')
    export_step(Compound(children=[fz,*parts.values()]), 'step/assembly.step')
if __name__=='__main__': main()
