# Static GLB -> one normalized, flat-colored Q7 mesh for the LOD compiler.
extends SceneTree

var verts=[]
var triangles=[]
var colors=[]
var lo=Vector3.INF
var hi=-Vector3.INF

# The two-argument interface remains byte-compatible with existing banks.
var policy="legacy"
var source_path=""
var fallback=null

func unsupported(node,mat,uv):
    var reasons=[]
    if node.material_overlay:reasons.append("overlay")
    if mat==null:return reasons
    if mat.next_pass:reasons.append("next_pass")
    if not mat is StandardMaterial3D:
        reasons.append(mat.get_class())
        return reasons
    if mat.transparency!=BaseMaterial3D.TRANSPARENCY_DISABLED:reasons.append("alpha")
    if mat.blend_mode!=BaseMaterial3D.BLEND_MODE_MIX:reasons.append("blend")
    if mat.cull_mode!=BaseMaterial3D.CULL_BACK:reasons.append("culling")
    if mat.depth_draw_mode!=BaseMaterial3D.DEPTH_DRAW_OPAQUE_ONLY or mat.no_depth_test:reasons.append("depth")
    if mat.metallic!=0 or mat.metallic_texture:reasons.append("metallic")
    if mat.roughness!=1 or mat.roughness_texture:reasons.append("roughness")
    if mat.normal_enabled:reasons.append("normal")
    if mat.emission_enabled or mat.ao_enabled or mat.detail_enabled or mat.clearcoat_enabled or mat.refraction_enabled or mat.heightmap_enabled or mat.rim_enabled or mat.anisotropy_enabled or mat.backlight_enabled or mat.subsurf_scatter_enabled:
        reasons.append("lighting/detail")
    if mat.albedo_texture:
        if uv==null:reasons.append("missing UV")
        if mat.uv1_triplanar or mat.uv1_offset!=Vector3.ZERO or mat.uv1_scale!=Vector3.ONE:
            reasons.append("UV transform")
    return reasons

func collect(node,transform,node_path=""):
    node_path+="/"+str(node.name)
    if node is Node3D: transform=transform*node.transform
    if node is MeshInstance3D and node.mesh:
        if node.skin:
            push_error("Use the rigged bank + DSK1 path for skinned GLBs")
            return false
        for s in node.mesh.get_surface_count():
            if node.mesh.surface_get_primitive_type(s)!=Mesh.PRIMITIVE_TRIANGLES: return false
            var a=node.mesh.surface_get_arrays(s)
            var v=a[Mesh.ARRAY_VERTEX]
            var uv=a[Mesh.ARRAY_TEX_UV]
            var col=a[Mesh.ARRAY_COLOR]
            var idx=a[Mesh.ARRAY_INDEX]
            if idx==null:idx=range(v.size())
            if idx.size()%3:return false
            var base=verts.size()
            for p in v:
                var world=transform*p
                if not world.is_finite():return false
                verts.append(world)
                lo=lo.min(world)
                hi=hi.max(world)
            var mat=node.get_active_material(s)
            var tint=Color.WHITE
            var image=null
            if policy!="legacy":
                var label=mat.resource_name if mat else "<default>"
                if label=="" and mat:label=mat.get_class()
                var context="scene=%s node=%s surface=%d material=%s target=Caanoo CPU/GLES1.1" % [source_path,node_path,s,label]
                var reasons=unsupported(node,mat,uv)
                if not (mat is BaseMaterial3D and mat.vertex_color_use_as_albedo):col=null
                var textured=mat is BaseMaterial3D and mat.albedo_texture!=null
                if col!=null or textured:
                    if policy!="approx":reasons.append("approximation disabled")
                    elif reasons.is_empty():print(context," approximation=face RGB565")
                if not reasons.is_empty():
                    var loss=" losses="+", ".join(reasons)
                    if fallback==null:
                        push_error(context+loss+"; supply an opaque material, allow approx for albedo, or set fallback=RRGGBB")
                        return false
                    print(context,loss," fallback=",fallback.to_html(false))
                    tint=fallback
                    col=null
                    mat=null
            if mat is BaseMaterial3D:
                tint=mat.albedo_color
                if mat.albedo_texture:
                    image=mat.albedo_texture.get_image()
                    if image and image.is_compressed() and image.decompress()!=OK:image=null
                    if image==null or image.is_empty():
                        push_error("scene=%s node=%s surface=%d material=%s target=Caanoo CPU/GLES1.1: provide readable albedo" % [source_path,node_path,s,mat.resource_name])
                        return false
            for i in range(0,idx.size(),3):
                var x=idx[i]
                var y=idx[i+1]
                var z=idx[i+2]
                var c=tint
                if col!=null:c*=(col[x]+col[y]+col[z])/3.0
                if image and uv!=null:
                    var t=(uv[x]+uv[y]+uv[z])/3.0
                    if policy=="legacy" or mat.texture_repeat:t=t.posmod(1.0)
                    else:t=t.clamp(Vector2.ZERO,Vector2.ONE)
                    c*=image.get_pixel(mini(int(t.x*image.get_width()),image.get_width()-1),mini(int(t.y*image.get_height()),image.get_height()-1))
                triangles.append([base+x,base+y,base+z])
                colors.append(c)
    for child in node.get_children():
        if not collect(child,transform,node_path): return false
    return true

func bake(path):
    var span=hi-lo
    var scale=maxf(span.y,maxf(span.x,span.z)/2.4)
    if scale<=0 or not is_finite(scale):return false
    var origin=Vector3((lo.x+hi.x)/2,lo.y,(lo.z+hi.z)/2)
    for grid in [40,32,24,18,14,10,8]:
        var points={}
        var faces=[]
        var seen={}
        for i in triangles.size():
            var ids=[]
            var pos=[]
            for j in triangles[i]:
                var v=(((verts[j]-origin)*grid/scale).round()*128.0/grid).round()
                pos.append(v)
                if not points.has(v):points[v]=points.size()
                ids.append(points[v])
            var n=(pos[1]-pos[0]).cross(pos[2]-pos[0])
            if n.length_squared()==0:continue
            var key=ids.duplicate()
            key.sort()
            if seen.has(key):continue
            seen[key]=true
            var c=(colors[i]*(0.82+0.39*n.normalized().dot(Vector3(-0.48,0.8,0.32)))).clamp()
            ids.append(((c.r8>>3)<<11)|((c.g8>>2)<<5)|(c.b8>>3))
            faces.append(ids)
        if points.size()>4096 or faces.size()>8192:continue
        if faces.is_empty():return false
        var f=FileAccess.open(path,FileAccess.WRITE)
        if not f:return false
        f.store_16(points.size())
        f.store_16(faces.size())
        for p in points:
            for axis in 3:f.store_16(int(p[axis])&65535)
        for face in faces:
            for number in face:f.store_16(number)
        f.flush()
        print("GLB vertices=",points.size()," faces=",faces.size()," grid=",grid)
        return f.get_error()==OK
    return false

func _initialize():
    var args=OS.get_cmdline_user_args()
    if args.size()<2 or args.size()>4:quit(2);return
    source_path=args[0]
    if args.size()>=3:policy=args[2]
    if not policy in ["legacy","strict","approx"]:
        push_error("Expected legacy, strict or approx")
        quit(2);return
    if args.size()==4:
        var rgb=args[3].trim_prefix("fallback=")
        if policy=="legacy" or not args[3].begins_with("fallback=") or rgb.length()!=6 or not rgb.is_valid_hex_number(false):
            push_error("Expected fallback=RRGGBB in strict or approx mode")
            quit(2);return
        fallback=Color.html(rgb)
    var doc=GLTFDocument.new()
    var state=GLTFState.new()
    if doc.append_from_file(args[0],state)!=OK:quit(2);return
    var scene=doc.generate_scene(state)
    if not scene:quit(2);return
    var dest=ProjectSettings.globalize_path(args[1])
    var tmp=dest+".tmp-"+str(OS.get_process_id())
    var ok=collect(scene,Transform3D.IDENTITY) and bake(tmp)
    scene.free()
    if ok:ok=DirAccess.rename_absolute(tmp,dest)==OK
    if not ok and FileAccess.file_exists(tmp):DirAccess.remove_absolute(tmp)
    quit(0 if ok else 2)
