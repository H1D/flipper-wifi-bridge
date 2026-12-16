"""Measure the vertical gap at the bottom of both end skirts against the original STEP."""
from rails import world_to_local, import_step, Axis, planes
import trimesh
import numpy as np

host = world_to_local(import_step("src/flipper.stp"))
shell = trimesh.util.concatenate([trimesh.load("view/"+name+".stl") for name in ("plain", "sleeve")])
# Measure the underlying end planes before the rear finger and its relief.
# The finger intentionally extends beyond the rear bevel.
for index,normal,offset in planes(host):
    error = shell.vertices @ np.array(tuple(normal)) - offset
    patch = np.all(abs(error[shell.faces]) < .002, axis=1)
    area = shell.area_faces[patch].sum()
    assert area > 5 and error.max() < .002, (index,area,error.max())
    print(index, "area on design plane, mm2", round(area, 2), "max deviation, mm", abs(error[shell.faces[patch]]).max())
samples = []
for y in np.linspace(-12,12,97):
    # The centre plane can coincide with vertices. A microscopic offset avoids ambiguity.
    y += .00001
    vertices = trimesh.intersections.mesh_plane(shell, [0,1,0], [0,y,0]).reshape(-1,3)
    for end, region in [('left', vertices[:,0] < 2), ('right', vertices[:,0] > 60.31)]:
        pts = vertices[region]
        x, _, z = pts[pts[:,0].argmin() if end=="left" else pts[:,0].argmax()]
        hits = host.find_intersection_points(Axis((x,y,10),(0,0,-1)))
        assert hits, (end,x,y)
        gap = z - max(point.Z for point,normal in hits)
        samples.append((end,y,x,z,gap))
for end in ('left','right'):
    gaps = [s[-1] for s in samples if s[0] == end]
    print(end, len(gaps), 'vertical gap (mm)',min(gaps),max(gaps),flush=True)
with open("check/rim.csv","w") as f:
    print("end,y_mm,x_mm,z_mm,vertical_gap_mm",file=f)
    for end,y,x,z,gap in samples:
        print(f"{end},{y:.5f},{x:.5f},{z:.5f},{gap:.5f}",file=f)
assert all(.26 < s[-1] < .95 for s in samples)
