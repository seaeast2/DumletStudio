# Standalone inspection scene, kept separate from the project's model IDs.
extends SceneTree

func surface(points,stream,count):
    var st=SurfaceTool.new()
    st.begin(Mesh.PRIMITIVE_TRIANGLES)
    var mat=StandardMaterial3D.new()
    mat.vertex_color_use_as_albedo=true
    mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    mat.cull_mode=BaseMaterial3D.CULL_DISABLED
    st.set_material(mat)
    for i in count:
        var ids=[stream.get_16(),stream.get_16(),stream.get_16()]
        var c=stream.get_16()
        st.set_color(Color((c>>11)/31.0,((c>>5)&63)/63.0,(c&31)/31.0))
        for id in ids:
            if id>=points.size():return null
            st.add_vertex(points[id])
    return st.commit()

func build():
    var bank=FileAccess.open("res://build/import.mesh",FileAccess.READ)
    var lod=FileAccess.open("res://build/import.lod",FileAccess.READ)
    if not bank or not lod or lod.get_buffer(4).get_string_from_ascii()!="DLO1":return false
    var n=bank.get_16()
    var faces=bank.get_16()
    var points=PackedVector3Array()
    for i in n:
        var v=bank.get_buffer(6)
        points.append(Vector3(v.decode_s16(0),v.decode_s16(2),v.decode_s16(4))/128.0)
    var rows=[[0,faces,surface(points,bank,faces)]]
    lod.get_32()
    if lod.get_16()!=1:return false
    for i in lod.get_16():
        if lod.get_8()!=0:return false
        var tier=lod.get_8()
        lod.get_16()
        if lod.get_16()!=n:return false
        var count=lod.get_16()
        rows.append([tier,count,surface(points,lod,count)])
        lod.seek(lod.get_position()+count)
    var root=Node3D.new()
    root.name="LODComparison"
    for j in rows.size():
        var row=rows[j]
        var m=MeshInstance3D.new()
        if not row[2]:root.free();return false
        m.mesh=row[2]
        m.name="LOD%d_%d_triangles"%[row[0],row[1]]
        m.position.x=(j-(rows.size()-1)*0.5)*2.8
        root.add_child(m)
        m.owner=root
        var label=Label3D.new()
        label.position.y=1.25
        label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
        label.text="LOD %d    %d tri"%[row[0],row[1]]
        m.add_child(label)
        label.owner=root
    var scene=PackedScene.new()
    var ok=scene.pack(root)==OK and ResourceSaver.save(scene,"res://build/lod-comparison.tscn")==OK
    root.free()
    print("LOD preview meshes=",rows.size())
    return ok

func _initialize():
    quit(0 if build() else 2)
