import bpy
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'SourceArt/Actors/Originals/HowToFish_Characters(1).blend'),load_ui=False,use_scripts=False)
for name in ('Default NPC_Outfit','Default NPC_CharacterHead'):
    o=bpy.data.objects[name]
    print('UV_LAYERS',name,[(u.name,u.active_render) for u in o.data.uv_layers])
    for mat in o.data.materials:
        print('MATERIAL',mat.name)
        if mat.use_nodes:
            for n in mat.node_tree.nodes:
                print('NODE',n.type,n.name,getattr(n,'uv_map',''),getattr(n,'attribute_name',''))
            for l in mat.node_tree.links:print('LINK',l.from_node.name,l.from_socket.name,'->',l.to_node.name,l.to_socket.name)
    for u in o.data.uv_layers:print('UV_SAMPLE',u.name,[list(x.uv) for x in list(u.data)[:5]])
