"""Check the nominal recess, flex envelope and vertical withdrawal path."""
from rails import *
import numpy as np
from manifold3d import Mesh, Manifold, Error

def volume(name):
    t=trimesh.load('view/'+name+'.stl')
    shape=Manifold(Mesh(t.vertices.astype('float32'),t.faces.astype('uint32')))
    assert shape.status()==Error.NoError and t.is_volume
    return shape
local=volume('recess')
plain=volume('plain')
tray=volume('tray')
# Only geometry added by the finger can contact the rim during release.
finger=tray-plain
assert finger.status()==Error.NoError
assert abs(finger.bounding_box()[4]-HW)<.001
assert (local^finger).volume()<1e-6
def collision(obj,lift):
    return (obj.translate((0,0,lift))^local).volume()
assert collision(finger,.25)<1e-6 and collision(finger,.50)>.001

# Approximate the spring by the end-loaded cantilever displacement curve.
# The finger bends towards the back (+Y). Measure geometric clearances only.
length=ROOT_X-RECESS_X
def released(dist):
    def flex(vertices):
        v=vertices.copy()
        q=np.maximum((ROOT_X-v[:,0])/length,0)
        v[:,1]+=dist*q*q*(3-q)*.5
        return v
    result=finger.warp_batch(flex)
    assert result.status()==Error.NoError
    return result

# Deflect while seated, then lift. The two paths are reversible.
for d in np.linspace(0,RELEASE,27):
    assert collision(released(d),0)<1e-6,d
# Sweep the host down through the entire lift with a 0.04 mm margin.
sweep=local.minkowski_sum(Manifold.cube((.08,.08,8.08)).translate((-.04,-.04,-8.04)))
assert sweep.status()==Error.NoError and sweep.volume()>local.volume()
for d in np.arange(.95,RELEASE+.001,.05):
    overlap=(released(d)^sweep).volume()
    print('Tip travel',round(d,2),'overlap mm3',round(overlap,6))
    if overlap<1.e-6: break
assert d<=RELEASE+1e-6 and overlap<1e-6
print('Clear with manual release', (released(RELEASE)^sweep).volume())
assert (released(RELEASE)^sweep).volume()<1e-6
back=trimesh.load('view/host.stl').bounds[1,1]
print('Clearance from the table at rest',back-HW)
assert back-HW>.49

# Sample the pad clear of the screw opening along the device's rear axis.
for x,z in [(-9.0,-5.5),(-8.8,-5.0),(-8.0,-4.5),(-7.2,-4.2),(-5.3,-6.2)]:
    start,end=(x,14,z),(x,6,z)
    pad=finger.ray_cast(start,end)
    rim=local.ray_cast(start,end)
    assert len(pad)==2 and rim
    gap=pad[-1].position[1]-rim[0].position[1]
    print('Rear clearance',x,z,round(gap,3))
    assert .24<gap<.32
