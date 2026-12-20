extends SceneTree

# DSK1 is paired with a specific Q7 mesh bank. Keys are local, not global.
const ACTIONS=["idle","walk","attack","skill","hit","die","dash"]
var SETS=ProjectSettings.get_setting("dumlet/editor/clips",["a","b","c"])
const SOCKETS=["Hand","Shield","String"]
var buf=StreamPeerBuffer.new()
var skeleton: Skeleton3D
var player: AnimationPlayer
var meshes={}
var n=0
var dropped=0.0
var names=[]
var valid=true

func fail(msg):
    printerr("Rig: ",msg)
    valid=false
    return false

func checksum(bytes):
    var h=2166136261
    for b in bytes: h=((h^b)*16777619)&0xffffffff
    return h

func key(p,q,prev=null):
    if not p.is_finite() or not q.is_finite() or p.length()>4 or not q.is_normalized():
        fail("invalid local transform")
        return []
    if prev!=null and prev.dot(q)<0: q=-q
    return [roundi(q.x*16384),roundi(q.y*16384),roundi(q.z*16384),roundi(q.w*16384),
        roundi(p.x*1024),roundi(p.y*1024),roundi(p.z*1024)]

func write_key(k):
    for v in k: buf.put_16(v)

func rigid(t):
    return t.is_finite() and t.basis.determinant()>0 and t.basis.is_equal_approx(t.basis.orthonormalized())

func clip(title):
    if not player.has_animation(title):
        print("Legacy fallback: ",title)
        buf.put_16(0)
        return true
    var anim=player.get_animation(title)
    var loop=anim.loop_mode==Animation.LOOP_LINEAR
    var frames=maxi(1,roundi(anim.length*20)+int(not loop))
    if frames>240 or anim.loop_mode==Animation.LOOP_PINGPONG: return fail(title+" duration or loop")
    var tracks={}
    for j in anim.get_track_count():
        if not anim.track_is_enabled(j): continue
        var path=anim.track_get_path(j)
        var type=anim.track_get_type(j)
        if path.get_subname_count()!=1 or player.get_node(player.root_node).get_node_or_null(NodePath(str(path.get_concatenated_names())))!=skeleton:
            return fail(title+" unexpected track "+str(path))
        var bone=skeleton.find_bone(path.get_subname(0))
        if bone<0 or type not in [Animation.TYPE_POSITION_3D,Animation.TYPE_ROTATION_3D] or not anim.track_get_key_count(j):
            return fail(title+" invalid bone track "+str(path))
        if not tracks.has(bone): tracks[bone]={}
        if tracks[bone].has(type): return fail(title+" duplicate track")
        tracks[bone][type]=j
    var active=[]
    for i in n:
        if not tracks.has(i): continue
        var rest=skeleton.get_bone_rest(i)
        var base=key(rest.origin,rest.basis.get_rotation_quaternion())
        var keys=[]
        var prev=rest.basis.get_rotation_quaternion()
        for f in frames:
            var time=anim.length*f/maxi(1,frames-int(not loop))
            var p=rest.origin
            var q=rest.basis.get_rotation_quaternion()
            if tracks[i].has(Animation.TYPE_POSITION_3D):
                p=anim.position_track_interpolate(tracks[i][Animation.TYPE_POSITION_3D],time)
            if tracks[i].has(Animation.TYPE_ROTATION_3D):
                q=anim.rotation_track_interpolate(tracks[i][Animation.TYPE_ROTATION_3D],time)
            if i==0:
                p.x=rest.origin.x
                p.z=rest.origin.z
            if prev.dot(q)<0: q=-q
            keys.append(key(p,q,prev))
            prev=q
        if keys.all(func(k):return k==keys[0]):
            if keys[0]==base: continue
            keys.resize(1)
        active.append([i,keys])
    buf.put_16(frames)
    buf.put_8(int(loop))
    buf.put_8(active.size())
    for a in active:
        buf.put_8(a[0])
        buf.put_8(a[1].size())
        for k in a[1]: write_key(k)
    return valid

func weights(id,points,used):
    var m=meshes[id]
    var skin=m.skin
    if not skin or not m.mesh or m.get_node_or_null(m.skeleton)!=skeleton or m.get_parent()!=skeleton or not m.transform.is_equal_approx(Transform3D.IDENTITY):
        return fail(str(m.name)+" skin or mesh space")
    var remap=[]
    for j in skin.get_bind_count():
        var b=skin.get_bind_bone(j)
        if skin.get_bind_name(j)!="": b=skeleton.find_bone(skin.get_bind_name(j))
        if b<0 or b>=n or not (skeleton.get_bone_global_rest(b)*skin.get_bind_pose(j)).is_equal_approx(Transform3D.IDENTITY):
            return fail(str(m.name)+" inconsistent inverse bind "+str(j))
        remap.append(b)
    var lookup={}
    for s in m.mesh.get_surface_count():
        var a=m.mesh.surface_get_arrays(s)
        var bones=a[Mesh.ARRAY_BONES]
        var values=a[Mesh.ARRAY_WEIGHTS]
        if not bones or not values: return fail("no weights")
        var stride=bones.size()/a[Mesh.ARRAY_VERTEX].size()
        if stride not in [4,8] or values.size()!=bones.size(): return fail("invalid influences")
        for i in a[Mesh.ARRAY_VERTEX].size():
            var influences=[]
            var sum=0.0
            for j in range(i*stride,(i+1)*stride):
                var w=values[j]
                if w==0: continue
                if not is_finite(w) or w<0 or bones[j]<0 or bones[j]>=remap.size(): return fail("invalid weight")
                influences.append([w,remap[bones[j]]])
                sum+=w
            if not influences: return fail("unweighted vertex")
            influences.sort_custom(func(x,y):return x[0]>y[0])
            if influences.size()==1: influences.append([0.0,influences[0][1]])
            var keep=influences[0][0]+influences[1][0]
            dropped=maxf(dropped,1-keep/sum)
            var v=Vector3i((a[Mesh.ARRAY_VERTEX][i]*128).round())
            var value=[influences[0][1],influences[1][1],roundi(influences[0][0]*255/keep)]
            if lookup.has(v) and lookup[v]!=value: return fail("ambiguous welded vertex "+str(v))
            lookup[v]=value
    buf.put_16(id)
    buf.put_16(points.size())
    for index in points.size():
        var v=points[index]
        if not used.has(index):
            buf.put_data(PackedByteArray([0,0,255]))
            continue
        if not lookup.has(v): return fail("bank mismatch Model%d "%id+str(v))
        for x in lookup[v]: buf.put_8(x)
    return true

func encode(scene,bank):
    var rigs=scene.find_children("*","Skeleton3D")
    var players=scene.find_children("*","AnimationPlayer")
    if rigs.size()!=1 or players.size()!=1: return fail("need one Skeleton3D and AnimationPlayer")
    skeleton=rigs[0]
    player=players[0]
    n=skeleton.get_bone_count()
    if n<1 or n>32 or skeleton.get_parent()!=scene or not skeleton.transform.is_equal_approx(Transform3D.IDENTITY): return fail("expected 1..32 bones in normalized space")
    for m in scene.find_children("Model*","MeshInstance3D"):
        var suffix=str(m.name).trim_prefix("Model")
        if not suffix.is_valid_int() or meshes.has(int(suffix)): return fail("model ID")
        meshes[int(suffix)]=m
    if not meshes or meshes.size()>32: return fail("need 1..32 models")
    buf.put_data("DSK1".to_ascii_buffer())
    buf.put_32(checksum(bank))
    buf.put_8(n)
    buf.put_8(meshes.size())
    for name in SOCKETS:
        var index=skeleton.find_bone(name)
        if index<0: return fail("missing socket "+name)
        buf.put_8(index)
    for i in n:
        var parent=skeleton.get_bone_parent(i)
        var name=skeleton.get_bone_name(i)
        if parent>=i or (parent<0 and i>0) or names.has(name): return fail("bone order "+name)
        names.append(name)
        buf.put_8(parent+1)
        var rest=skeleton.get_bone_rest(i)
        if not rigid(rest): return fail("scale or mirror on "+name)
        for t in [rest,skeleton.get_bone_global_rest(i).affine_inverse()]:
            write_key(key(t.origin,t.basis.get_rotation_quaternion()))
    for job in SETS:
        for action in ACTIONS:
            if not clip(job+"_"+action): return false
    var src=StreamPeerBuffer.new()
    src.data_array=bank
    var id=0
    while src.get_available_bytes()>0:
        if src.get_available_bytes()<4: return fail("short bank")
        var nv=src.get_u16()
        var nf=src.get_u16()
        if nv<1 or nv>4096 or nf>8192 or src.get_available_bytes()<6*nv+8*nf: return fail("bank limits")
        if meshes.has(id):
            var points=[]
            for i in nv: points.append(Vector3i(src.get_16(),src.get_16(),src.get_16()))
            var used={}
            for tri in nf:
                for j in 3:
                    var index=src.get_u16()
                    if index>=nv: return fail("bad face")
                    used[index]=true
                src.get_u16()
            if not weights(id,points,used): return false
        else: src.seek(src.get_position()+nv*6+nf*8)
        id+=1
    for model in meshes:
        if model<0 or model>=id: return fail("unknown model")
    if not valid or buf.get_size()>131068: return fail("invalid key or rig exceeds 128 KiB")
    buf.put_32(checksum(buf.data_array))
    print("DSK1 bones=",n," models=",meshes.size()," bytes=",buf.get_size()," worst discarded weight=",dropped)
    return true

func _initialize():
    var args=OS.get_cmdline_user_args()
    quit(1)
    if args.size()!=3: return
    var packed=load(args[0])
    if not packed: return
    var scene=packed.instantiate()
    if not scene: return
    var ok=encode(scene,FileAccess.get_file_as_bytes(args[1]))
    scene.free()
    if not ok: return
    var out=FileAccess.open(args[2],FileAccess.WRITE)
    if not out: return
    out.store_buffer(buf.data_array)
    out.flush()
    if out.get_error()==OK and out.get_length()==buf.get_size(): quit(0)
