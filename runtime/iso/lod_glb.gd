# Static GLB -> one normalized, flat-colored Q7 mesh for the LOD compiler.
extends SceneTree

var verts=[]
var triangles=[]
var colors=[]
var lo=Vector3.INF
var hi=-Vector3.INF

func collect(node,transform):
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
            if mat is BaseMaterial3D:
                tint=mat.albedo_color
                if mat.albedo_texture:
                    image=mat.albedo_texture.get_image()
                    if image and image.is_compressed() and image.decompress()!=OK:return false
            for i in range(0,idx.size(),3):
                var x=idx[i]
                var y=idx[i+1]
                var z=idx[i+2]
                var c=tint
                if col!=null:c*=(col[x]+col[y]+col[z])/3.0
                if image and uv!=null:
                    var t=((uv[x]+uv[y]+uv[z])/3.0).posmod(1.0)
                    c*=image.get_pixel(int(t.x*image.get_width()),int(t.y*image.get_height()))
                triangles.append([base+x,base+y,base+z])
                colors.append(c)
    for child in node.get_children():
        if not collect(child,transform): return false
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
    if args.size()!=2:quit(2);return
    var doc=GLTFDocument.new()
    var state=GLTFState.new()
    if doc.append_from_file(args[0],state)!=OK:quit(2);return
    var scene=doc.generate_scene(state)
    if not scene:quit(2);return
    var ok=collect(scene,Transform3D.IDENTITY) and bake(args[1])
    scene.free()
    quit(0 if ok else 2)
