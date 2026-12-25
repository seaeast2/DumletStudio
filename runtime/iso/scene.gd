# Bake the same triangle bank for Godot and export edited Node3D transforms.
extends SceneTree

func _initialize():
    var args := OS.get_cmdline_user_args()
    if args.size() == 2 and args[0] == "meshes":
        quit(0 if meshes(args[1]) else 1)
    elif args.size() == 3 and args[0] == "panels":
        quit(0 if panels(args[1],args[2]) else 1)
    elif args.size() == 3 and args[0] == "backdrop":
        quit(0 if backdrop(args[1],args[2]) else 1)
    elif args.size() == 3 and args[0] == "export":
        quit(0 if export_layout(args[1],args[2]) else 1)
    else:
        push_error("Expected meshes BANK or export SCENE OUTPUT or backdrop IMAGE OUTPUT")
        quit(1)

func signed16(f: FileAccess) -> int:
    var n := f.get_16()
    return n if n < 32768 else n - 65536

func meshes(bank: String) -> bool:
    var f := FileAccess.open(bank,FileAccess.READ)
    if not f: return false
    DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("res://models"))
    var idx := 0
    while f.get_position() < f.get_length():
        var w0 := f.get_16()
        var w1 := f.get_16()
        var has_uv := false
        var nv := w0
        var nf := w1
        var tw := 0
        var th := 0
        var tflags := 0
        if w0 == 0x5444 and w1 == 0x314d: # "DTM1" little-endian
            nv = f.get_16()
            nf = f.get_16()
            tw = f.get_16()
            th = f.get_16()
            tflags = f.get_16()
            var _res := f.get_16()
            has_uv = true
        if nv < 1 or nv > 4096 or nf < 1 or nf > 8192 or f.get_length()-f.get_position() < 6*nv+8*nf:
            return false
        var points := PackedVector3Array()
        for i in nv:
            points.append(Vector3(signed16(f),signed16(f),signed16(f))/128.0)
        var faces := []
        for i in nf:
            faces.append([f.get_16(),f.get_16(),f.get_16(),f.get_16()])
        var uvs := PackedVector2Array()
        if has_uv:
            if f.get_length()-f.get_position() < 12*nf: return false
            for i in nf*3:
                var uu := float(f.get_16())/65535.0
                var vv := float(f.get_16())/65535.0
                uvs.append(Vector2(uu,vv))
        var tex: ImageTexture = null
        if has_uv and tw > 0 and th > 0:
            if f.get_length()-f.get_position() < 2*tw*th: return false
            var img_data := PackedByteArray()
            img_data.resize(tw*th*3)
            for p in tw*th:
                var px := f.get_16()
                img_data[p*3]   = ((px >> 11) & 31) * 255 / 31
                img_data[p*3+1] = ((px >> 5) & 63) * 255 / 63
                img_data[p*3+2] = (px & 31) * 255 / 31
            var img := Image.create_from_data(tw,th,false,Image.FORMAT_RGB8,img_data)
            tex = ImageTexture.create_from_image(img)
        var st := SurfaceTool.new()
        st.begin(Mesh.PRIMITIVE_TRIANGLES)
        var mat := StandardMaterial3D.new()
        mat.vertex_color_use_as_albedo = true
        mat.cull_mode = BaseMaterial3D.CULL_DISABLED
        mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
        if tex:
            mat.albedo_texture = tex
        st.set_material(mat)
        for i in nf:
            var face: Array = faces[i]
            var c: int = face[3]
            st.set_color(Color(float(c>>11)/31.0,float((c>>5)&63)/63.0,float(c&31)/31.0))
            for j in 3:
                var v: int = face[j]
                if v >= nv: return false
                if has_uv:
                    st.set_uv(uvs[i*3+j])
                st.add_vertex(points[v])
        if ResourceSaver.save(st.commit(),"res://models/m%d.res"%idx) != OK:return false
        idx+=1
    print("Studio 3D models: ",idx)
    return idx>0

func export_layout(path: String,output: String) -> bool:
    var packed := load(path) as PackedScene
    if not packed: return false
    var scene := packed.instantiate()
    var rows := PackedInt32Array()
    var ok := collect(scene,Transform3D.IDENTITY,rows)
    scene.free()
    if not ok or rows.size()>64*6 or rows.is_empty():return false
    var f := FileAccess.open(output,FileAccess.WRITE)
    if not f:return false
    f.store_16(rows.size()/6)
    for n in rows:f.store_16(n&65535)
    f.flush()
    print("Studio 3D placements: ",rows.size()/6)
    return f.get_error()==OK

func collect(node: Node,t: Transform3D,rows: PackedInt32Array) -> bool:
    if node is Node3D:
        if not node.visible:return true
        t=t*node.transform
    if node is MeshInstance3D and not node.has_meta("preview_only"):
        if not node.mesh:return false
        var path: String=node.mesh.resource_path
        var id:=path.get_file().get_basename().trim_prefix("m").to_int()
        var s:=t.basis.get_scale()
        var yaw:=atan2(t.basis.z.x,t.basis.z.z)
        if path!="res://models/m%d.res"%id or not s.is_equal_approx(Vector3.ONE*s.x) or s.x<=0 or not t.basis.orthonormalized().is_equal_approx(Basis(Vector3.UP,yaw)):
            push_error("Use a bank model, uniform positive scale and Y rotation: "+node.name)
            return false
        var pos:=t.origin*16.0+Vector3(160,0,210)
        if pos.x < -64 or pos.x > 384 or abs(pos.y)>128 or pos.z < -64 or pos.z > 448 or s.x*16<1 or s.x*16>128:
            push_error("Placement exceeds the native viewport bounds: "+node.name)
            return false
        rows.append_array(PackedInt32Array([id,roundi(pos.x),roundi(pos.y),roundi(pos.z),roundi(s.x*16),roundi(yaw*16/TAU)&15]))
    for child in node.get_children():
        if not collect(child,t,rows): return false
    return true

# Produce the little-endian RGB565 buffer used by both render paths.
func backdrop(path: String, output: String) -> bool:
    var bitmap := Image.load_from_file(path)
    if not bitmap or bitmap.is_empty(): return false
    var w := bitmap.get_width()
    var h := bitmap.get_height()
    var unit := mini(w / 4, h / 3)
    if unit < 1: return false
    bitmap = bitmap.get_region(Rect2((w-unit*4)/2, (h-unit*3)/2, unit*4, unit*3))
    bitmap.convert(Image.FORMAT_RGB8)
    bitmap.resize(320,240,Image.INTERPOLATE_LANCZOS)
    var file := FileAccess.open(output,FileAccess.WRITE)
    if not file: return false
    return write_rgb565(bitmap,file)

# Four equal panoramic strips per sheet. Trim the seams before resampling.
func panels(path: String, output: String) -> bool:
    var sheet := Image.load_from_file(path)
    if not sheet or sheet.is_empty() or sheet.get_height()%4 != 0: return false
    var h := sheet.get_height()/4
    if h < 107: return false
    var file := FileAccess.open(output,FileAccess.WRITE)
    if not file: return false
    sheet.convert(Image.FORMAT_RGB8)
    var trim := h/100
    for row in range(4):
        var panel := sheet.get_region(Rect2i(0,row*h+trim,sheet.get_width(),h-2*trim))
        panel.resize(320,107,Image.INTERPOLATE_LANCZOS)
        if not write_rgb565(panel,file): return false
    return true

func write_rgb565(bitmap: Image, file: FileAccess) -> bool:
    var rgb := bitmap.get_data()
    for i in range(0,rgb.size(),3):
        file.store_16(((rgb[i] >> 3) << 11) | ((rgb[i+1] >> 2) << 5) | (rgb[i+2] >> 3))
    return file.get_error() == OK
