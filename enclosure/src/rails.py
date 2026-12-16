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
# Front elevation tangents from the Flipper STEP. z is relative to the tray floor.
from math import tan, radians
SLOPE=tan(radians(35))
L=6.75
SEAM=.14
# The seam turns inwards after a short flat on each printed edge.
LAND=.12
SCARF=.65
RAMP_GAP=.26
WINDOW_HEIGHT=8.40
WINDOW_WIDTH=10.45
LEFT=-12.4
STOP=54.65
R=68.30
SHIFT=5.90
OFFSET=.45
EXTRA=.50
H=7.95+EXTRA
FLOOR=.64
OD=2.00
WIRE_Z=(FLOOR+2.30+EXTRA)/2
HW=12.05
CLEAR=.22
SLOT=10.48
SIDE=SLOT-CLEAR
LIP=9.10
TOP=3.50
LEDGE=TOP+.22
PCB=2.30+EXTRA
PITCH=2.54
P9=34.19
V=2.2
PIN_X=49.95
PIN_Z=1.78
PIN_LENGTH=23.60
PIN_DIAMETER=1.75
ENTRY_RUN=.80
ENTRY_FLARE=.45
NOSE_BEVEL=.55
def B(a,b,c,d,e,f):
    return Pos((a+b)/2,-(c+d)/2,(e+f)/2)*Box(b-a,d-c,f-e)
def profile(x0,x1,pts):
    return extrude(Plane.YZ.offset(x0)*Polygon(*[(-v,h) for v,h in pts],align=None),amount=x1-x0,dir=(1,0,0))
def longitudinal(v0,v1,pts):
    return extrude(Plane.XZ.offset(v0)*Polygon(*pts,align=None),amount=v1-v0,dir=(0,-1,0))
def plan_cut(z0,z1,pts):
    """Prism in physical XY coordinates for side lead-ins."""
    return extrude(Plane.XY.offset(z0)*Polygon(*pts,align=None),amount=z1-z0,dir=(0,0,1))

def mouth(x,scale):
    # Flare the two tracks together. Keep extra wall at the thin front PCB relief.
    w=SLOT+ENTRY_FLARE*scale
    h=LEDGE+EXTRA+.30*scale
    floor=-.18-.25*scale
    front=10.92+.25*scale
    return Plane.YZ.offset(x)*Polygon(
        (-front,h),(w,h),(w,floor),(-w,floor),(-w,2.08-.20*scale),
        (-front,2.08-.20*scale),align=None)

RIB_LEAD=.45
def retaining_rib(x0,x1,v0,v1,z):
    # A flat bearing surface between two ramps, clear of the solder tails.
    return longitudinal(v0,v1,[(x0,z+RIB_LEAD),(x0+.70,z),(x1-.70,z),
                                (x1,z+RIB_LEAD),(x1,7.20),(x0,7.20)])
def along_v(x,h,v0,v1,r):
    return Pos(x,-(v0+v1)/2,h)*Rot(90,0,0)*Cylinder(r,v1-v0)

def pin_lead(v,r,depth):
    # The filament travels from the rear towards the screen, along increasing v.
    return Pos(PIN_X,-v,PIN_Z)*Rot(90,0,0)*Cone(r+depth,r,depth,
        align=(Align.CENTER,Align.CENTER,Align.MIN))

def world_to_local(obj):
    return Pos(0,-10.45,-33.65)*Rot(0,0,-90)*Rot(0,90,0)*obj

def board():
    return Pos(10.70+SHIFT,-OFFSET,PCB)*Rot(0,0,90)*import_step('src/board.step')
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
    half=[(0,6.52+EXTRA),(7.7,6.52+EXTRA),(9.56,4.66+EXTRA),(9.56,LEDGE),(SLOT,LEDGE),
          (SLOT,-.18),(LIP,-.18),(LIP,-14.0)]
    return half+[(-v,z) for v,z in half[:0:-1]]
# Face numbers in the supplied, unmodified STEP. These planar patches are
# encoded as B-splines, so verify their supporting planes before extending.
SHOULDERS=(794,956,538,1029,802,962,599,1033)
def reference_planes(fz):
    fs=list(fz.faces())
    for i in SHOULDERS:
        face=fs[i]
        n=face.normal_at()
        d=n.dot(face.center())
        assert all(abs(n.dot(v.center())-d)<.002 for v in face.vertices()),i
        yield i,n,d

def planes(fz):
    # Join the original front and rear break lines by one plane per end.
    # All four original planes at an end have the same slope in elevation.
    refs={i:(n,d) for i,n,d in reference_planes(fz)}
    def crossing(i,j):
        a,b=refs[i]
        c,d=refs[j]
        det=a.X*c.Y-a.Y*c.X
        return Vector((b*c.Y-d*a.Y)/det,(d*a.X-b*c.X)/det,0)
    for name,sign,front,rear,f,r in [('left',-1,538,1029,794,956),('right',1,599,1033,802,962)]:
        a,b=crossing(front,f),crossing(rear,r)
        n=(b-a).cross(Vector(-sign*SLOPE,0,1)).normalized()*sign
        yield front,*refs[front]
        yield name,n,n.dot(a)
        yield rear,*refs[rear]

def joint(outer,back_plane,plug):
    # Both sides of the scarf use the same roof, side and shoulder planes.
    # Offset a 45 degree ramp from each exposed face, then stop it on a flat.
    x=L-SEAM if plug else L
    land=LAND+(RAMP_GAP-SEAM if plug else 0)
    tip=x+SCARF-(RAMP_GAP-SEAM if plug else 0)
    edge=B(x,tip,-14,14,-10,10)
    diag=2**-.5
    faces=[(Vector(0,0,1),H),back_plane]
    for sign in (-1,1):
        faces.extend([(Vector(0,sign,0),HW),(Vector(0,sign*diag,diag),(HW+H-3.15)*diag)])
    for n,d in faces:
        # x - x_start <= depth below the outside surface - land
        m=n+Vector(1,0,0)
        edge=split(edge,bisect_by=Plane(origin=m*((d+x-land)/m.dot(m)),z_dir=m),keep=Keep.BOTTOM)
    tool=B(LEFT-1,x,-14,14,-10,10)+edge
    return (outer & tool) if plug else (outer-tool)

def envelope(fz):
    outer=profile(-14,70,[(-HW,-8),(HW,-8),(HW,4.80+EXTRA),(HW-3.15,H),(-HW+3.15,H),(-HW,4.80+EXTRA)])
    for i,n,d in planes(fz):
        outer=split(outer,bisect_by=Plane(origin=n*d,z_dir=n),keep=Keep.BOTTOM)
    # Trim only the lower edge so the mating surface does not taper to zero.
    outer-=profile(-14,70,[(-14,-10),(14,-10),(14,-3.7),(12.05,-3.34),
                             (8.05,-1.23),(-3.85,-.58),(-8.1,-.83),(-12.05,-5.83),(-14,-6.6)])
    outer-=B(49.16,60.3,-8.8,8.8,-10,.28)
    # Keep only the outer shell. Discard disconnected volumes inside the display and buttons.
    return max((outer-(Pos(0,0,.27)*fz)).solids(),key=lambda s:s.volume)

# Blind cuts, with a solid roof under every recess. The inside of the
# sleeve and the screen opening are unchanged.
def panel(shell):
    cuts=[
        [(24.9,-6.32),(28.52,-2.70),(40.1,-2.70),(42.52,-5.12),
         (48.26,-5.12),(47.86,-6.0),(42.14,-6.0),(39.72,-3.58),
         (28.90,-3.58),(26.16,-6.32)],
        [(24.90,6.12),(26.16,6.12),(28.14,4.14),(34.52,4.14),
         (35.4,3.26),(27.76,3.26)],
    ]
    for p in cuts:
        shell-=plan_cut(H-.32,H+.4,p)
    # A shallow bevel along the three long slots catches side light.
    for i in range(3):
        x=44.2+i*3.06
        y=-3.48+i*.72
        def slot(z,flare):
            dx=.46*flare
            edge=1.101*flare
            end=.46*(5.68-y)
            return Plane.XY.offset(z)*Polygon((x-edge-dx,y-flare),(x+1.66+edge-dx,y-flare),
                (x+1.66+end+edge+dx,5.68+flare),(x+end-edge+dx,5.68+flare),align=None)
        shell-=loft([slot(H-.32,0),slot(H-.14,0),slot(H+.05,.19)],ruled=True)
    # Echo the grip on the front land beside the pin, clear of the bore.
    for i in range(3):
        x=39.3+2.10*i
        shell-=longitudinal(HW-.35,HW+.3,[(x,.45),(x+1.05,.45),
            (x+2.68,4.0),(x+1.63,4.0)])
    return shell

def cap(outer,back_plane):
    shell=joint(outer,back_plane,False)
    shell-=profile(L-1,STOP,slot_section())
    shell-=B(L-1,4.25+SHIFT,OFFSET-4.92,OFFSET+4.92,6.40,7.02+EXTRA)
    shell-=B(L-1,30,9.95,10.92,2.08,LEDGE+EXTRA)
    shell-=B(L-1,30,-10.48,10.48,3.55,LEDGE+EXTRA)
    shell-=loft([mouth(L,1),mouth(L+ENTRY_RUN,0)],ruled=True)
    # Taper the transition out of the wider PCB pocket, including its front wall.
    shell-=longitudinal(-SLOT,SLOT,[(30,LEDGE),(30,LEDGE+EXTRA),(30+.80,LEDGE)])
    shell-=loft([Plane.YZ.offset(x)*Polygon((-w,2.08),(-w,h),(-10,h),(-10,2.08),align=None)
                 for x,w,h in [(30,10.92,LEDGE+EXTRA),(30+.80,SLOT,LEDGE)]],ruled=True)
    toe=longitudinal(-9.65,9.65,[(52.87,.12),(STOP+.5,.12),(STOP+.5,2.38),
                                  (54.23,2.38),(53.15,1.30),(52.87,.74)])
    shell+=toe
    # Window with a two-sided rim, and a short bridge across its width when printed on end.
    s0=Pos(12.2+SHIFT,-OFFSET,6.40+EXTRA)*RectangleRounded(WINDOW_HEIGHT,WINDOW_WIDTH,.52)
    s1=Pos(12.2+SHIFT,-OFFSET,6.86+EXTRA)*RectangleRounded(WINDOW_HEIGHT,WINDOW_WIDTH,.52)
    s2=Pos(12.2+SHIFT,-OFFSET,H+.05)*RectangleRounded(WINDOW_HEIGHT+2.28,WINDOW_WIDTH+2.28,.98)
    shell-=loft([s0,s1,s2],ruled=True)
    # A rear-edge land bears on the pin carrier beyond the GND wire.
    # The lower channel through the leading end lets it travel past the nose.
    shell+=retaining_rib(41.25,48.02,-.10,1.52,3.55)
    # Limit lift on the opposite end while leaving room for the solder joints.
    shell+=retaining_rib(33.05,41.50,.05,3.70,5.84)
    # Cross-pin. Only the front wall has the close fit. The lead-ins
    # centre the filament as it enters the sleeve and then the front wall.
    shell-=along_v(PIN_X,PIN_Z,-13,10.65,1.02)
    shell-=along_v(PIN_X,PIN_Z,10.55,13,.89)
    shell-=pin_lead(-HW,1.02,.27)
    shell-=pin_lead(SLOT,.89,.34)
    return panel(shell)

def tray(outer,back_plane):
    end=STOP-.18
    body=B(L-SEAM,end,-SIDE,SIDE,0,2.30)
    body+=B(L-SEAM,29.35,-SIDE,SIDE,2.15,PCB)
    # Rails have a continuous top land beyond the PCB, and flat undersides.
    body+=B(23.37+SHIFT,end,-SIDE,SIDE,2.1,TOP)
    # The board slides USB first into the left end of the drawer.
    plug=joint(outer,back_plane,True)
    plug-=B(3.92,8,OFFSET-10.43,OFFSET+10.43,PCB,3.72+EXTRA)
    plug-=B(1.95,8,OFFSET-4.80,OFFSET+4.80,3.2+EXTRA,7.02+EXTRA)
    # Ease the board and USB-C pocket entrances on the inside of the end cap.
    lip=L+SCARF-RAMP_GAP
    for radius,z in [(10.43,3.72+EXTRA),(4.80,7.02+EXTRA)]:
        plug-=longitudinal(OFFSET-radius,OFFSET+radius,[(lip-.45,z),(lip,z+.27),(lip,z)])
    body+=plug
    # Chamfered underside at the leading end slides onto the third, transverse, rail.
    body+=B(51.95,end,-8.8,8.8,3.2,4.45)
    body-=longitudinal(-10.8,10.8,[(51.52,-1),(55,-1),(55,2.67),(54.19,2.67),(51.52,0)])
    # Keep full-length side lands under the guides. Ease the nose at entry.
    for sign in [-1,1]:
        low,high=sorted((sign*8.98,sign*SIDE))
        body+=B(51.3,52.42,low,high,0,TOP)
    # PCB and insulated wire beds. The continuous underside is 0.64 mm thick.
    body-=B(.65+SHIFT,30.45,-7.72,10.7,FLOOR,3.75)
    body-=B(21+SHIFT,32.59,-7.72,-3.60,FLOOR,3.80)
    body-=B(21+SHIFT,32.59,2.50,9.58,FLOOR,3.80)
    body-=B(29.95,32.59,-4.6,4.6,FLOOR,3.80)
    body-=B(29,48.50,4.69,9.57,2.2,3.85)
    body-=B(29,48.50,-8.60,-.28,2.2,3.85)
    # Broad bearing lands under the PCB beyond the solder pads.
    body+=B(12.1+SHIFT,24.5+SHIFT,9.53,SIDE,.61,PCB)
    body+=B(20.8+SHIFT,24.15+SHIFT,-3.35,2.52,.61,PCB)
    body+=B(23.37+SHIFT,24.15+SHIFT,-3.35,2.52,PCB-.08,TOP)
    # Plate carrying the 1x6 header. Only six pin holes go through the floor.
    body-=B(31.7,48.59,-.34,4.72,3.34,4.3)
    body-=B(32.77,48.31,V-1.42,V+1.42,.80,3.9)
    for i in range(6):
        p=P9+i*PITCH
        body-=B(p-.60,p+.60,V-.60,V+.60,-1,1.0)
    body-=B(40.9,55,-.34,1.77,3.30,5.4)
    body-=along_v(PIN_X,PIN_Z,-12,12,1.075)

    body-=pin_lead(-SIDE,1.075,.20)
    # Taper the tray nose in plan and the short running pads from below.
    # Keep the straight part of each rail at its original width.
    for sign in (-1,1):
        body-=plan_cut(-1,5,[(end-1.10,sign*SIDE),(end,sign*SIDE),
                              (end,sign*(SIDE-NOSE_BEVEL))])
        low,high=sorted((sign*8.98,sign*SIDE))
        body-=longitudinal(low,high,[(51.87,0),(52.42,0),(52.42,.35)])
        low,high=sorted((sign*8.80,sign*SIDE))
        body-=longitudinal(low,high,[(end-.5,TOP),(end,TOP),(end,TOP-.30)])
        body-=profile(L-SEAM,end,[(sign*SIDE,0),(sign*(SIDE-.20),0),(sign*SIDE,.20)])
    # Widen the passage for the low header rib at both ends of the bridge.
    for x,direction in [(51.95,1),(end,-1)]:
        for y,side in [(-1.77,-1),(.34,1)]:
            body-=plan_cut(3.30,4.60,[(x,y),(x,y+side*.40),(x+direction*.70,y)])
        body-=longitudinal(-8.80,8.80,[(x,4.45),(x,4.10),(x+direction*.60,4.45)])
    return body

# The diagonal grip covers the upper screw recess. The arm is continuous
# through the dogleg, with all texture confined to the wider end pad.
RECESS_X=-7.20
RECESS_Z=-6.65
LIFT=.46
ROOT_X=4.60
ARM_THICKNESS=.96
TIP_Y=8.42
RELEASE=1.30
GRIP_DEPTH=.32
def rear_finger(body):
    inner=HW-ARM_THICKNESS
    # Keep the PCB pocket and the upper part of the end bevel intact.
    relief=B(-11,ROOT_X,-14,-10.39,-10,2.38)
    root_edge=[e for e in relief.edges().filter_by(Axis.Z)
               if e.center().X>ROOT_X-.01 and e.center().Y<10.40]
    body-=fillet(root_edge,.56)
    # Seen from behind, the two 45 degree steps follow the rear bevel.
    outline=[(6.26,1.92),(3.36,1.92),(.12,-1.32),(-1.90,-1.32),
             (-4.18,-3.60),(-8.42,-3.60),(-9.85,-5.03),(-9.85,-7.40),
             (-8.53,-8.72),(-5.84,-8.72),(-3.55,-6.43),(-3.55,-5.83),
             (-1.64,-3.92),(.38,-3.92),(2.62,-1.68),(6.26,-1.68)]
    finger=longitudinal(-HW,-inner,outline)
    # Soften the re-entrant corners at the changes of direction.
    finger=fillet(finger.edges().filter_by(Axis.Y),.32)
    finger=chamfer(finger.edges().group_by(Axis.Y)[-1],.22)
    # Back the grip with extra material so the grooves leave a full web.
    pad=[(-4.54,-3.86),(-8.26,-3.86),(-9.59,-5.19),(-9.59,-7.25),
         (-8.38,-8.46),(-5.99,-8.46),(-4.54,-7.01)]
    finger+=longitudinal(-inner-.04,-inner+.36,pad)
    for dx in (-1.34,0,1.34):
        x=RECESS_X+dx
        bottom=-7.70+max(0,-dx)*.45
        top=-4.62-max(0,dx)*.45
        def slot(z): return x+.46*(z+6.16)
        cut=[(slot(bottom)-.37,bottom),(slot(bottom)+.37,bottom),
             (slot(top)+.37,top),(slot(top)-.37,top)]
        finger-=longitudinal(-HW-.20,-HW+GRIP_DEPTH,cut)
    # Flare the root gradually on its inner face.
    gusset=plan_cut(-1.62,1.60,[(ROOT_X-.84,inner+.02),(ROOT_X+.06,inner+.02),(ROOT_X+.06,inner-.32)])
    finger+=gusset
    x,z=RECESS_X,RECESS_Z+LIFT
    head=along_v(x,z,-inner,-9.60,1.03)
    ramp=Pos(x,TIP_Y,z)*Rot(-90,0,0)*Cone(.44,1.03,9.60-TIP_Y,
        align=(Align.CENTER,Align.CENTER,Align.MIN))
    ramp=fillet(ramp.edges().group_by(Axis.Y)[0],.22)
    return body+finger+head+ramp

def wires():
    # Single-layer wire centres in physical routing coordinates (X, v, Z).
    # All four ends terminate on the six-way header. The last straight sections
    # of the two TX/RX tails are stripped beside the two UART posts.
    z=WIRE_Z
    paths=[
      [(11.54,9.34,z),(11.54,4.10,z),(29.98,4.10,z),(32.08,4.12,4.60),(34.19,V,4.60)],
      [(9.00,9.34,z),(9.00,-5.45,z),(29.98,-5.45,z),(32.07,-5.9,4.60),(39.27,-5.9,4.60),(39.27,V,4.60)],
      [(14.08,9.34,z),(14.08,6.27,z),(29.98,6.27,z),(32.07,6.18,4.60),(44.35,6.18,4.60),(44.35,3.55,4.60)],
      [(16.62,9.34,z),(17.62,8.44,z),(29.98,8.44,z),(32.07,8.36,4.60),(46.89,8.36,4.60),(46.89,3.55,4.60)]]
    result={}
    for name,p in zip(['red','black','blue','green'],paths):
        line=Polyline(*[(x,-v,z) for x,v,z in p])
        edges=list(line.edges())
        blend=[1.50]*(len(edges)-1)
        blend[1:3]=[1.25,1.25]
        if name=="red": blend[-1]=1.30
        from math import tan,acos
        pieces=[]
        start=edges[0]@0
        for pre,post,r in zip(edges,edges[1:],blend):
            u,v=pre%1,post%0
            d=r*tan(acos(u.dot(v))/2)
            a,b=(pre@1)-d*u,(pre@1)+d*v
            assert (a-start).dot(u)>0,(name,a,start)
            pieces.extend([Edge.make_line(start,a),Edge.make_tangent_arc(a,u,b)])
            start=b
        pieces.append(Edge.make_line(start,edges[-1]@1))
        path=Wire(pieces)
        result[name]=sweep(Plane(origin=path@0,z_dir=path%0)*Circle(OD/2),path)
        if name in ('blue','green'):
            tail=Pos(p[-1][0],-2.90,4.60)*Rot(90,0,0)*Cylinder(.22,1.50)
            result[name]+=tail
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
    fz=world_to_local(import_step("src/flipper.stp"))
    export_stl(fz,"view/host.stl",tolerance=.013,angular_tolerance=.1)
    outside=envelope(fz)
    faces={i:(n,d) for i,n,d in planes(fz)}
    c,plain=cap(outside,faces[1029]),tray(outside,faces[1029])
    export_stl(plain,"view/plain.stl",tolerance=.012,angular_tolerance=.08)
    export_step(plain,'step/tray-plain.step')
    save_print(Rot(90,0,0)*plain,'tray-plain')
    t=rear_finger(plain)
    esp,hdr=board(),header()
    pin=along_v(PIN_X,PIN_Z,-PIN_LENGTH/2,PIN_LENGTH/2,PIN_DIAMETER/2)
    parts={'sleeve':c,'tray':t,'key':pin,'esp':esp,'header':hdr,**wires()}
    for n,o in parts.items():
        o.label=n
        assert o.is_valid and (n in ("esp","header") or len(o.solids())==1), n
        print(n,o.is_valid,len(o.solids()),o.bounding_box())
        export_stl(o,'view/'+n+'.stl',tolerance=.018,angular_tolerance=.1)
    for n in ('esp','header'):
        for j,o in enumerate(parts[n].solids()):export_stl(o,f'view/{n}_{j}.stl')
    for a,b in itertools.combinations(parts,2):
        if 'header' in (a,b) and (a in ['green','blue','black','red'] or b in ['green','blue','black','red']): continue
        inter=parts[a]&parts[b]
        assert inter.volume<1e-6, (a,b,inter.volume,inter.bounding_box())
    assert (t & fz).volume<1e-6
    # The geometry around the recess is also used to check the release path.
    local=fz & B(-10.5,6.6,-14,-6,-10,3)
    export_stl(local,'view/recess.stl',tolerance=.005,angular_tolerance=.05)
    for n,obj in [('sleeve',c),('plain',plain),('pins',hdr)]:
        vol=(fz&obj).volume
        print(n,'vs device',vol)
        assert vol<1e-6
        for dz in (.4,1.5,3,5,6):
            hit=(fz & (Pos(0,0,dz)*obj)).volume
            assert hit<1.e-6, (n,dz,hit)
    for n,o in [('sleeve',c),('tray',t)]:
        export_step(o,f'step/{n}.step')
    # Put the entire flat right end on the build plate.
    from math import degrees, asin
    tilt=degrees(asin(-faces['right'][0].Y))
    print("Print tilt",tilt)
    save_print(Rot(tilt,0,0)*Rot(0,125,0)*c,'sleeve')
    save_print(Rot(90,0,0)*t,'tray')
    export_step(Compound(children=[c,t,pin]), 'step/enclosure.step')
    export_step(Compound(children=list(parts.values())), 'step/module.step')
    export_step(Compound(children=[fz,*parts.values()]), 'step/assembly.step')
if __name__=='__main__': main()
