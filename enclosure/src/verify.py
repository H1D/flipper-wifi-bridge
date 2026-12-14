from rails import *

import manifold3d as m
import numpy as np
def solid(mesh):
    a=m.Manifold(m.Mesh(np.asarray(mesh.vertices,dtype='float32'),np.asarray(mesh.faces,dtype='uint32')))
    assert a.status()==m.Error.NoError
    return a
def read(n):return trimesh.load('view/'+n+'.stl')
c=solid(read('sleeve'))
# Find all swept obstruction by adding an axis-aligned line with 0.04 mm skin.
# This includes every pose on the 60 mm insertion, even between sample points.
swept=c.minkowski_sum(m.Manifold.cube((60.08,.08,.08)).translate((-.04,-.04,-.04)))
print('expanded sleeve',swept.num_tri(),swept.status(),swept.volume())
assert swept.status()==m.Error.NoError and swept.volume()>c.volume()
assert abs((PCB-FLOOR)-2.16)<1e-6
# The hook moves inwards during travel. Check the undeflected closed pose,
# and the region inside the rear spring slot at maximum deflection.
rest=solid(read('tray'))
assert (rest ^ c).volume()<1e-6
assert (rest ^ swept).volume()>0.5
# Approximate the tip travel with a point load at the hook. This is a geometric test, not FEA.
travel=ENGAGE+.095
deflection=lambda x:travel*np.maximum(x-ARM_ROOT,0)**2*(3*(HOOK-ARM_ROOT)-np.maximum(x-ARM_ROOT,0))/(2*(HOOK-ARM_ROOT)**3)
def move(x):return np.where(x<=HOOK,deflection(x),travel*(1+1.5*(x-HOOK)/(HOOK-ARM_ROOT)))
assert move(ARM_ROOT)==0
assert ARM_INNER-move(ARM_END)>RELIEF+.12
assert SLOT+ENGAGE-travel<SLOT-.04
print('Wire space',PCB-FLOOR,'mm; hook motion',travel,'mm; remaining slot at tip',ARM_INNER-move(ARM_END)-RELIEF)
# Overbound the deflected hook and arm by including all space between
# the compressed inner and outer extremes, through the length of the spring.
uncaught=rest-m.Manifold.cube((ARM_END-HOOK+.1,3,4)).translate((HOOK-.05,SIDE,-.1))
envelope=m.Manifold.cube((ARM_END-ARM_ROOT,SLOT-.07-(ARM_INNER-move(ARM_END)),TOP)).translate((ARM_ROOT,ARM_INNER-move(ARM_END),0))
compressed=uncaught+envelope
assert compressed.status()==m.Error.NoError
# The opening retracts the hook far enough to pass inside the sleeve, but
# the rear wire must stay on the other side of the slot.
assert (solid(read('black'))^envelope).volume()<1e-6
for n in ('tray','esp','header','green','black','red','blue'):
    pieces=[read(f'{n}_{i}') for i in range({'esp':8,'header':7}[n])] if n in ('esp','header') else [read(n)]
    hits=[(compressed^swept).volume()] if n=='tray' else [(solid(o)^swept).volume() for o in pieces]
    print(n,len(hits),'swept collision',sum(hits))
    assert max(hits)<1e-6

# Compare the front elevation of the printed parts with the STEP's shoulder lines.
for h in np.arange(0.,H,.25):
    for name,side,ref in [('tray',np.min,LX+h*SLOPE),('sleeve',np.max,RX-h*SLOPE)]:
        section=trimesh.intersections.mesh_plane(read(name),[0,0,1],[0,0,h])
        x=side(section[:,:,0])
        assert abs(x-ref)<.01,(name,h,x,ref)
print('Both front edges match their 55 degree design lines within 0.01 mm in the mesh')

# Measure the actual STL cross-section at the four wire centres in the bed.
def cross_section(name):
    return trimesh.intersections.mesh_plane(read(name),[1,0,0],[23,0,0])[:,:,1:]
def heights(lines,y):
    a,b=lines[:,0],lines[:,1]
    sel=(a[:,0]>y)!=(b[:,0]>y)
    a,b=a[sel],b[sel]
    return a[:,1]+(b[:,1]-a[:,1])*(y-a[:,0])/(b[:,0]-a[:,0])
base=cross_section('tray')
board_outline=cross_section('esp')
for name in ('red','black','blue','green'):
    wire=cross_section(name)
    y=(wire[:,:,0].min()+wire[:,:,0].max())/2
    bottom=max(heights(base,y))
    top=min(heights(board_outline,y))
    low,high=wire[:,:,1].min(),wire[:,:,1].max()
    print(name,'bed height',round(top-bottom,3),'clearances',round(low-bottom,3),round(top-high,3))
    assert abs(top-bottom-2.16)<.001
    assert min(low-bottom,top-high)>.079

# The first 2 mm of entry only involve the plastic nose. Sweep a range
# of hand-guided approaches from either side, all ending on centre.
# Translate the sleeve in the opposite direction and add 0.04 mm skin.
def entry_sweep(sleeve):
    start=STOP-.18-L
    points=[(start-depth+dx,offset+dy,dz)
            for depth,spread in [(0,.80),(2,0)]
            for offset in (-spread,spread)
            for dx,dy,dz in itertools.product((-.04,.04),repeat=3)]
    path=m.Manifold.hull_points(np.array(points))
    entry=sleeve.minkowski_sum(path)
    assert entry.status()==m.Error.NoError and entry.volume()>sleeve.volume()
    return entry
entry_hit=(rest ^ entry_sweep(c)).volume()
print('Entry from +/-0.80 mm off centre, aligned after 2 mm, collision mm3',entry_hit)
assert entry_hit<1e-6

# Check the ends of the low rib and its flat central bearing on the final mesh.
rib=trimesh.intersections.mesh_plane(read('sleeve'),[0,1,0],[0,-1.0,0])[:,:,[0,2]]
for x,z in [(41.60,3.55+RIB_LEAD/2),(44,3.55),(47.67,3.55+RIB_LEAD/2)]:
    assert abs(min(heights(rib,x))-z)<.001
# Keep the vertical locking face between the two small corner bevels.
tab=trimesh.intersections.mesh_plane(read('tray'),[0,0,1],[0,0,1.75])[:,:,:2]
for x,outer in [(HOOK-.05,SIDE),(HOOK+.05,SLOT+ENGAGE),(HOOK+2,SLOT+ENGAGE)]:
    assert abs(max(heights(tab,x))-outer)<.001
print('Header rib ramps and square lock shoulder verified')
