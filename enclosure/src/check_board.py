"""Insert the bare board from the right, with the USB end leading, before fitting the header."""
from rails import *
import numpy as np
from manifold3d import Mesh, Manifold, Error

def solid(name):
    m=trimesh.load('view/'+name+'.stl')
    shape=Manifold(Mesh(m.vertices.astype('float32'),m.faces.astype('uint32')))
    assert shape.status()==Error.NoError
    return shape
tray=solid('tray')
pivot=np.array([4.1,0,PCB])
poses=[(x,3.55) for x in np.linspace(4.5,0,46)]+[(0,a) for a in np.linspace(3.55,0,37)]
for i in range(8):
    part=solid(f'esp_{i}').translate(-pivot)
    for x,a in poses:
        placed=part.rotate((0,-a,0)).translate(pivot+[x,0,0])
        hit=placed ^ tray
        assert hit.volume()<1e-6,(i,x,a,hit.volume(),hit.bounding_box())
print('Board insertion clear in',len(poses),'poses.')
