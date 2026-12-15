from pathlib import Path
import bpy
from mathutils import Matrix, Vector

root = Path(__file__).resolve().parent
scene = bpy.context.scene
scene.frame_set(1)
deps = bpy.context.evaluated_depsgraph_get()
parts = {}
for obj in list(scene.objects):
    if not obj.parent or obj.type not in {'MESH', 'FONT'} or obj.hide_render:
        continue
    group = obj.parent.name.split('.')[0]
    name = obj.name.split('.')[0]
    if group.startswith('05 ') or (group.startswith('AtomS3') and name in {'042','RX   OK','Link','MESH','Divider','Active area'}):
        continue
    delta = obj.parent.location.copy()
    if group == '01   Housing':
        distance = {'backplate':174, 'M3 nut':61, 'Cap':252, 'M3':252}.get(name, 0)
        delta.y = distance
        group = 'Housing' if not distance else 'Rear ' + str(distance)
    if group == 'Regulator':
        delta.x = 0
    if group.startswith('AtomS3'):
        group = 'AtomS3'
        delta = Vector((0,0,177))
    if name == 'Indicator':
        group = 'Error LED' if obj.location.x < -20 else 'Power LED'
    if name == 'Feed':
        group = 'Feed'
    item = obj.evaluated_get(deps)
    mesh = bpy.data.meshes.new_from_object(item)
    mesh.transform(item.matrix_world)
    mesh.transform(Matrix.Translation(-delta))
    parts.setdefault((group, tuple(delta)), []).append(mesh)

bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
for (group, delta), meshes in parts.items():
    bpy.ops.object.select_all(action='DESELECT')
    for mesh in meshes:
        obj = bpy.data.objects.new(group, mesh)
        scene.collection.objects.link(obj)
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
    bpy.ops.object.join()
    obj.name = group
    x,y,z = delta
    obj['spread'] = [x,z,-y]

bpy.ops.object.select_all(action='DESELECT')
for obj in scene.objects:
    if 'spread' in obj:
        obj.select_set(True)
bpy.ops.export_scene.gltf(filepath=str(root.parent/'Bontastic/web/assets/bt02.glb'),use_selection=True,export_extras=True,export_animations=False,export_texcoords=False,export_yup=True)
