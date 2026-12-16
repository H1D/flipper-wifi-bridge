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
rest=solid(read('tray'))

for n in ('tray','plain','esp','header','green','black','red','blue'):
    pieces=[read(f'{n}_{i}') for i in range({'esp':8,'header':7}[n])] if n in ('esp','header') else [read(n)]
    hits=[(solid(o)^swept).volume() for o in pieces]
    print(n,len(hits),'swept collision',sum(hits))
    assert max(hits)<1e-6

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


# Moving the pin axially from the back sweeps a cylinder. Verify the
# full insertion path and confirm it locks the drawer in the closed sleeve.
pin=solid(read('key'))
full_pin=m.Manifold.cylinder(51,PIN_DIAMETER/2,quality=128).rotate((-90,0,0)).translate((PIN_X,-PIN_LENGTH/2,PIN_Z))
for n in ('sleeve','tray','esp','header','green','black','red','blue'):
    pieces=[read(f'{n}_{i}') for i in range({'esp':8,'header':7}[n])] if n in ('esp','header') else [read(n)]
    assert all((solid(obj)^full_pin).volume()<1e-6 for obj in pieces),n
assert (rest.translate((-.5,0,0))^pin).volume()>.5
assert (pin.translate((-.5,0,0))^c).volume()>.1
assert abs((2*HW-PIN_LENGTH)/2-.25)<1e-6
print('Filament insertion clear. Cross-pin blocks withdrawal. Recess per end',HW-PIN_LENGTH/2)

# Check the ends of the low rib and its flat central bearing on the final mesh.
rib=trimesh.intersections.mesh_plane(read('sleeve'),[0,1,0],[0,-1.0,0])[:,:,[0,2]]
for x,z in [(41.60,3.55+RIB_LEAD/2),(44,3.55),(47.67,3.55+RIB_LEAD/2)]:
    assert abs(min(heights(rib,x))-z)<.001
print('Integrated header stop and both ramps verified')

# Check the actual OLED throat just above the inner roof. X follows the
# short dimension of the display, Y follows the 72-pixel rows.
lid=read('sleeve')
rings=lid.section([0,0,1],[0,0,7.18]).discrete
window=next(r for r in rings if r[:,0].min()>12 and r[:,0].max()<24)
assert np.allclose(np.ptp(window[:,:2],axis=0),[WINDOW_HEIGHT,WINDOW_WIDTH],atol=.001)
active=read('esp_3').bounds[:,:2]
margins=np.array([active[0]-window[:,:2].min(axis=0),window[:,:2].max(axis=0)-active[1]])
print('OLED margins (X, Y)',margins.round(3))
assert margins[:,0].min()>1.60 and margins[:,1].min()>.62

# Check both scarf faces and the short outer flats on three cross sections.
for normal,origin,axis,sign,surface in [([0,1,0],[0,-.45,0],2,1,H),
        ([0,0,1],[0,0,-1.00],1,1,HW),([0,0,1],[0,0,2.50],1,-1,HW)]:
    def section(mesh):
        seg=trimesh.intersections.mesh_plane(mesh,normal,origin)[:,:,[axis,0]]
        seg[:,:,0]=surface-sign*seg[:,:,0]
        return seg
    sa,sb=section(lid),section(read('tray'))
    for depth in [.06,.30,.45,.60]:
        a=min(heights(sa,depth))
        b=max(n for n in heights(sb,depth) if n<L+1.)
        assert abs(a-(L+max(0,depth-LAND)))<.002,(a,b,depth)
        assert abs(a-b-(SEAM if depth<LAND else RAMP_GAP))<.002,(a,b,depth)
    assert b>L+.20
    print('Blocked normal sight line at',axis,sign,'by depth 0.60 mm')
