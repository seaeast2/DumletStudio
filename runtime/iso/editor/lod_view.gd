@tool
extends RefCounted

# Reuse the native face stream. MeshInstance resources in models/ stay unchanged.
static func preview(id:int,mode:int,floor_quality:int,pixels:int):
    var fallback=[0,0,null]
    if not FileAccess.file_exists("res://build/lod.bin"): return fallback
    var bank=FileAccess.open(ProjectSettings.get_setting("dumlet/lighting/bank","res://assets/tide.mesh"),FileAccess.READ)
    var f=FileAccess.open("res://build/lod.bin",FileAccess.READ)
    if not bank or not f or f.get_buffer(4).get_string_from_ascii()!="DLO1": return fallback
    f.get_32()
    if f.get_16()<=id: return fallback
    var count=f.get_16()
    var nv=0
    for i in id+1:
        nv=bank.get_16()
        var nf=bank.get_16()
        if nv<1 or nv>4096 or nf<1 or nf>8192: return fallback
        if i==id: fallback[1]=nf
        else: bank.seek(bank.get_position()+nv*6+nf*8)
    var best=0
    var offset=0
    var faces=0
    for i in count:
        var source=f.get_8()
        var tier=f.get_8()
        var limit=f.get_8()
        f.get_8()
        var points=f.get_16()
        var n=f.get_16()
        if n<1 or n>8192 or f.get_position()+9*n>f.get_length()-4: return fallback
        if source==id and points==nv and tier>best and tier<=2-floor_quality and pixels<=limit:
            if (mode==0 and pixels<=(28 if tier==2 else 56)) or mode>tier:
                best=tier
                offset=f.get_position()
                faces=n
        f.seek(f.get_position()+9*n)
    if not best: return fallback
    var data=bank.get_buffer(nv*6)
    if data.size()!=nv*6:return fallback
    var st=SurfaceTool.new()
    st.begin(Mesh.PRIMITIVE_TRIANGLES)
    var mat=StandardMaterial3D.new()
    mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    mat.vertex_color_use_as_albedo=true
    mat.cull_mode=BaseMaterial3D.CULL_DISABLED
    st.set_material(mat)
    f.seek(offset)
    for i in faces:
        var tri=[f.get_16(),f.get_16(),f.get_16()]
        var c=f.get_16()
        st.set_color(Color((c>>11)/31.0,((c>>5)&63)/63.0,(c&31)/31.0))
        for v in tri:
            if v>=nv:return fallback
            st.add_vertex(Vector3(data.decode_s16(v*6),data.decode_s16(v*6+2),data.decode_s16(v*6+4))/128.0)
    return [best,faces,st.commit()]
