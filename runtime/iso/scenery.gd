# DUV1, static opaque surfaces. Source scenes remain editable in Godot.
extends SceneTree
var surfaces=[]
var maps=[]
var keys={}
var camera
var problem=""

func reject(reason):
    problem=reason
    return false

func visit(n, parent):
    if not n is Node3D: return reject("unexpected node "+str(n.name))
    var world=parent*n.transform
    if n is Camera3D:
        if camera!=null or n.projection!=Camera3D.PROJECTION_PERSPECTIVE or absf(world.basis.y.y-1)>0.0001 or not is_equal_approx(n.near,0.1) or not is_equal_approx(n.far,100.0):
            return reject("one upright perspective camera, near 0.1 far 100 required")
        camera=[world.origin,n.fov,world.basis.get_euler().y]
    elif n is MeshInstance3D:
        if n.skin or not n.mesh or not world.is_finite() or world.basis.determinant()<=0:
            return reject("expected static mesh and positive transform")
        for i in n.mesh.get_surface_count():
            var mat=n.get_active_material(i)
            var label="%s surface=%d "%[n.name,i]
            if not mat is StandardMaterial3D or n.material_overlay or mat.next_pass or mat.transparency!=0 or mat.cull_mode!=0 or mat.no_depth_test or mat.depth_draw_mode!=0 or mat.blend_mode!=0 or mat.metallic or mat.metallic_texture or mat.roughness!=1 or mat.roughness_texture or mat.normal_enabled or mat.emission_enabled or mat.detail_enabled or mat.ao_enabled or mat.vertex_color_use_as_albedo or mat.uv1_triplanar or mat.uv1_scale!=Vector3.ONE or mat.uv1_offset!=Vector3.ZERO:
                return reject(label+"use opaque StandardMaterial3D with baked base color only")
            var id=mat.get_instance_id()
            if not keys.has(id):
                var img=mat.albedo_texture.get_image() if mat.albedo_texture else Image.create(256,256,false,Image.FORMAT_RGB8)
                if not img or img.get_size()!=Vector2i(256,256) or (img.is_compressed() and img.decompress()!=OK):
                    return reject(label+"need readable 256x256 albedo")
                if not mat.albedo_texture:img.fill(Color.WHITE)
                var buf=StreamPeerBuffer.new()
                buf.put_u32(int(mat.texture_repeat))
                for y in 256:
                    for x in 256:
                        var c=(img.get_pixel(x,y)*mat.albedo_color).clamp()
                        buf.put_u16(((c.r8>>3)<<11)|((c.g8>>2)<<5)|(c.b8>>3))
                var key=buf.data_array
                var found=maps.find(key)
                if found<0:
                    found=maps.size()
                    maps.append(key)
                keys[id]=found
            var a=n.mesh.surface_get_arrays(i)
            var pos=a[Mesh.ARRAY_VERTEX]
            var uv=a[Mesh.ARRAY_TEX_UV]
            var idx=a[Mesh.ARRAY_INDEX]
            if idx==null:idx=range(pos.size())
            if n.mesh.surface_get_primitive_type(i)!=Mesh.PRIMITIVE_TRIANGLES or not pos.size() or pos.size()>4096 or idx.size()%3 or not idx.size() or idx.size()>24576:
                return reject(label+"triangle count or topology")
            if mat.albedo_texture and (uv==null or uv.size()!=pos.size()):return reject(label+"missing UV")
            var data=StreamPeerBuffer.new()
            data.put_u32(pos.size())
            data.put_u32(idx.size())
            data.put_u32(keys[id])
            for p in pos:
                var q=world*p
                for j in 3:data.put_float(q[j])
            for k in pos.size():
                var t=uv[k] if uv!=null else Vector2.ZERO
                data.put_float(t.x)
                data.put_float(t.y)
            for k in range(0,idx.size(),3):
                for j in [0,2,1]:
                    var v=idx[k+j]
                    if v<0 or v>=pos.size():return reject(label+"bad index")
                    data.put_u16(v)
            surfaces.append(data.data_array)
    for child in n.get_children():
        if not visit(child,world):return false
    return true

func _initialize():
    var args=OS.get_cmdline_user_args()
    var scene=load(args[0]).instantiate()
    var ok=visit(scene,Transform3D.IDENTITY)
    scene.free()
    if not ok or not camera or surfaces.is_empty() or surfaces.size()>64 or maps.size()>16:
        push_error(args[0]+" DUV1 invalid camera or surfaces "+problem)
        quit(2)
        return
    var file=FileAccess.open(args[1],FileAccess.WRITE)
    if not file:quit(2);return
    file.store_buffer("DUV1".to_ascii_buffer())
    file.store_32(surfaces.size())
    file.store_32(maps.size())
    file.store_32(0)
    for i in 3:file.store_float(camera[0][i])
    file.store_float(camera[1])
    file.store_float(camera[2])
    for buf in maps+surfaces:file.store_buffer(buf)
    var size=file.get_position()
    file.seek(12)
    file.store_32(size)
    file.flush()
    print("DUV1 surfaces=",surfaces.size()," maps=",maps.size()," bytes=",size)
    quit(0 if file.get_error()==OK else 2)
