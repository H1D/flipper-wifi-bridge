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
for n in ('tray','esp','header','keeper','green','black','red','blue'):
    pieces=[read(f'{n}_{i}') for i in range({'esp':8,'header':7}[n])] if n in ('esp','header') else [read(n)]
    hits=[(solid(o)^swept).volume() for o in pieces]
    print(n,len(hits),'swept collision',sum(hits))
    assert max(hits)<1e-6
