extends SceneTree

# DLV3. Little-endian signed 16-bit fields and fixed, zero-terminated strings.
var data = StreamPeerBuffer.new()
var ids = {}
var links = {}
var primary = {}
var total = 0
var context = ""
var models = 0

func invalid(reason):
    printerr(context, " — ", reason)
    return false

func label(s, size):
    if s.strip_edges().is_empty() or len(s)>=mini(size,51): return invalid("text length must be 1..%d"%(mini(size,51)-1))
    for i in len(s):
        if s.unicode_at(i)<32 or s.unicode_at(i)>126: return invalid("use printable ASCII")
    var bytes = s.to_ascii_buffer()
    bytes.resize(size)
    data.put_data(bytes)
    return true

func stage(path):
    context = path
    var scene = load(path)
    if not scene: return invalid("cannot load scene")
    var root = scene.instantiate()
    if not root: return invalid("cannot instantiate scene")
    var ok = encode(root,path)
    root.free()
    return ok

func encode(root,path):
    if root.get_script()!=load("res://addons/studio_iso/level.gd") or root.transform!=Transform3D.IDENTITY:
        return invalid("expected untransformed level root")
    var id = root.stage_id
    if id<1 or id>32767 or ids.has(id): return invalid("invalid or duplicate ID %d"%id)
    ids[id] = path
    var markers = root.get_children()
    # Scenery is exported by scenery.gd. Do not count the linked background as a marker.
    for child in markers.duplicate():
        if child is Camera3D or child.is_in_group("stage_meta"):
            markers.erase(child)
            continue
        if child.name=="Scenery" and child.scene_file_path!="":
            var manifest=JSON.parse_string(FileAccess.get_file_as_string("res://project.json"))
            if child.scene_file_path!="res://"+str(manifest.get("scenery","")) or child.transform!=Transform3D.IDENTITY:
                return invalid("link the configured scenery scene at identity")
            markers.erase(child)
    if markers.size()>32: return invalid("maximum 32 markers per level")
    if not export_actors(markers,id,path): return false
    total += markers.size()
    data.put_16(id)
    data.put_16(markers.size())
    data.put_16(int(root.use_quay))
    if not label(root.stage_title,40): return false
    if not bake_sky(root): return false
    var counts = [0,0,0,0]
    var required = [0,0,0,0]
    var gates = {}
    var switches = {}
    var boxes = []
    var starts = []
    var xp = 0
    for m in markers:
        context = path+"/"+str(m.name)
        var k = m.kind
        if not m.transform.is_finite() or not m.scale.is_equal_approx(Vector3.ONE) or (k not in [9,10] and m.position.y!=0) or absf(m.rotation.x)+absf(m.rotation.z)>0.001 or (not k in [5,8] and m.rotation.y!=0):
            return invalid("use X/Z, Area and model yaw only")
        if absf(m.position.x)>14 or absf(m.position.z)>14: return invalid("position outside ±14")
        var x = roundi(m.position.x*16)
        var z = roundi(m.position.z*16)
        if not m.area.is_finite(): return invalid("invalid area")
        if not is_finite(m.radius) or not is_finite(m.base_y) or not is_finite(m.collision_height) or m.radius<0 or m.radius>14 or m.base_y< -8 or m.base_y>7.9375 or m.collision_height<0.0625 or m.collision_height>15.9375:
            return invalid("invalid collision dimensions")
        if m.collision_layer<0 or m.collision_layer>31 or m.collision_mask<0 or m.collision_mask>31:
            return invalid("invalid collision filters")
        var shape=m.sensor_shape if k==6 else 0
        if shape<0 or shape>3: return invalid("invalid sensor shape")
        var radius=roundi(m.radius*16)
        if m.radius>0 and not radius: return invalid("radius below precision")
        if not radius: radius=[6,0,0,6,10,48,16,0,0][clampi(k,0,8)]
        var width=0
        var depth=0
        if k in [1,2,6] and shape!=1:
            if minf(m.area.x,m.area.y)<=0 or maxf(m.area.x,m.area.y)>28: return invalid("invalid area")
            width=roundi(m.area.x*16)
            depth=roundi(m.area.y*16)
            if mini(width,depth)<(16 if k==1 else 1): return invalid("area below precision")
            if shape==2: depth=0
            if shape==3: width=0
        var w=width>>1
        var h=depth>>1
        var extent=radius if shape==1 or k in [0,3,4,5] else 0
        if abs(x)+maxi(extent,(width+1)>>1)>224 or abs(z)+maxi(extent,(depth+1)>>1)>224:
            return invalid("outside ±14")
        var v = [0,0,0,0]
        match k:
            0:
                required[0]+=1
                if m.preview_class<0 or m.preview_class>2 or m.clip_set<0 or m.clip_set>4: return invalid("player animation")
                v=[m.preview_class,m.clip_set,0,0]
            1:
                if m.surface<0 or m.surface>3: return invalid("surface")
                v[0]=m.surface
            2:
                if m.gate<0 or m.gate>15: return invalid("gate")
                if m.gate: gates[m.gate]=context
                boxes.append([Rect2i(x-w,z-h,width,depth),m])
                v[0]=m.gate
                if keys.has(m.actor_id):
                    switches[m.gate]=context
                    v[3]=m.actor_id
            3:
                if m.wave<1 or m.wave>3 or m.enemy<0 or m.enemy>3 or m.count<1 or m.hp<0 or m.hp>30000: return invalid("enemy settings")
                counts[m.wave]+=m.count
                if counts[m.wave]>8: return invalid("more than eight enemies in one wave")
                v=[m.enemy,m.wave,m.count,m.hp]
            4:
                required[1]+=1
                if m.boss< -1 or m.boss>7 or m.pattern< -1 or m.pattern>10 or m.hp<0 or m.hp>30000: return invalid("boss settings")
                v=[m.boss,m.pattern,m.hp,0]
            5,8:
                if m.model<1 or m.model>=models or m.height<1 or m.height>128: return invalid("model or height")
                if m.lod_mode<0 or m.lod_mode>3 or m.lod_minimum<0 or m.lod_minimum>2: return invalid("invalid LOD policy")
                v=[m.model,m.height,roundi(m.rotation.y*8/PI)&15,m.lod_mode+4*m.lod_minimum]
            6:
                if m.effect==0 and m.value>=1 and m.value<=15: switches[m.value]=context
                elif m.effect==1 and m.value>0 and m.value<=100: xp+=m.value
                else: return invalid("trigger settings")
                if xp>100: return invalid("maximum 100 trigger XP per level")
                v=[m.effect,m.value,0,0]
            7:
                required[2+int(m.optional)]+=1
                if m.optional and (not m.destination or m.automatic_position): return invalid("optional exits require a fixed location and destination")
                if m.destination==id: return invalid("self link")
                if m.destination: links[context]=m.destination
                if not m.optional: primary[id]=m.destination
                v=[m.destination,int(m.optional),int(m.automatic_position),0]
            9:
                if m.fx_error()!="": return invalid(m.fx_error())
                v=[roundi(m.position.y*16),m.fx_anchor,0,0]
            10: v=[roundi(m.position.y*16),0,0,0]
            _: return invalid("unknown marker")
        if k in [0,3,4]: starts.append([Vector2i(x,z),context,radius,m])
        for number in [k,x,z,w,h]+v: data.put_16(number)
        if m.is_lamp():
            if m.lamp_error()!="": return invalid(m.lamp_error())
            data.put_data(m.lamp_payload())
        elif k==9: data.put_data(m.fx_bytes())
        elif not label(m.message if k==5 else "-",64): return false
        for value in [shape,radius,roundi(m.base_y*16)&255,roundi(m.collision_height*16),m.collision_layer,m.collision_mask,width&1,depth&1,int(m.cast_contact),int(m.receive_contact)]:
            data.put_8(value)
    context=path
    if required not in [[1,1,1,0],[1,1,1,1]]: return invalid("need one player, boss and primary exit, at most one optional exit")
    for start in starts:
        for box in boxes:
            var actor=start[3]
            var wall=box[1]
            var group=actor.collision_layer if actor.collision_layer else (2 if actor.kind==0 else 4)
            if not (group&wall.collision_mask) or not (actor.collision_mask&(wall.collision_layer if wall.collision_layer else 1)): continue
            if roundi(actor.base_y*16)+roundi(actor.collision_height*16)<=roundi(wall.base_y*16) or roundi(wall.base_y*16)+roundi(wall.collision_height*16)<=roundi(actor.base_y*16): continue
            var closest=start[0].clamp(box[0].position,box[0].end)
            if (closest-start[0]).length_squared()<start[2]*start[2]:
                return invalid(start[1]+" starts inside collision "+str(wall.name))
    for g in gates:
        if not switches.has(g): return invalid(gates[g]+" missing trigger")
    for g in switches:
        if not gates.has(g): return invalid(switches[g]+" missing gate")
    return true

func _initialize():
    quit(0 if export_levels() else 1)

func export_levels():
    var args=OS.get_cmdline_user_args()
    if args.size()!=4: return invalid("expected directory output required_count model_count")
    models=int(args[3])
    data.put_data("DLV3".to_ascii_buffer())
    data.put_32(0)
    var files=DirAccess.get_files_at(args[0])
    files.sort()
    for name in files:
        if name.ends_with(".tscn") and not stage(args[0].path_join(name)): return false
    if ids.is_empty() or ids.size()>256 or total>2048: return invalid("catalog capacity exceeded or empty")
    for i in range(1,int(args[2])+1):
        if not ids.has(i): return invalid("missing ID %d"%i)
    for path in links:
        if not ids.has(links[path]): return invalid(path+" missing destination %d"%links[path])
    for start in primary:
        var seen={}
        var target=start
        while target:
            if seen.has(target): return invalid(ids[target]+" primary exits form a loop")
            seen[target]=true
            target=primary[target]
    if not bake_bank(): return false
    data.seek(4)
    data.put_16(ids.size())
    data.put_16(total)
    var bytes=data.data_array
    var hash32=2166136261
    for b in bytes: hash32=((hash32^b)*16777619)&0xffffffff
    var out=FileAccess.open(args[1],FileAccess.WRITE)
    if not out: return invalid("cannot open output")
    out.store_buffer(bytes)
    out.store_32(hash32)
    out.flush()
    if out.get_error()!=OK or out.get_length()!=bytes.size()+4: return invalid("write failed")
    var manifest=FileAccess.open(args[1]+".json",FileAccess.WRITE)
    if not manifest: return invalid("cannot write class table")
    manifest.store_string(JSON.stringify(actors))
    manifest.close()
    print("DLV3 levels=",ids.size()," markers=",total," bytes=",out.get_length())
    return true

# 27 quantized normal directions. Store Q7 gains relative to the existing
# baked day bank. Preserve its original highlights at the neutral setting.
func bake_sky(root):
    var env=root.lighting()
    var ambient: Color=env[0]
    var sun: Color=env[1]
    var toward: Vector3=env[2]
    var power: float=env[3]
    if root.sky<0 or root.sky>3 or ambient!=ambient.clamp() or sun!=sun.clamp() or not toward.is_finite() or toward.length()<0.001 or not is_finite(power) or power<0 or power>2 or root.contact_opacity<0 or root.contact_opacity>100:
        return invalid("invalid lighting environment")
    toward=toward.normalized()
    for value in [ambient.r8,ambient.g8,ambient.b8,root.contact_opacity,int(root.receive_shadows),roundi(toward.x*100)&255,roundi(toward.z*100)&255]:
        data.put_8(value)
    for i in 27:
        var normal=Vector3(i%3-1,int(i/3)%3-1,int(i/9)-1).normalized()
        var old=maxf(0,normal.dot(Vector3(-0.48,0.8,0.32).normalized()))
        var direct=maxf(0,normal.dot(toward))*power
        for k in 3:
            var gain=ambient[k]*(1.0-0.34*old)+0.34*sun[k]*direct
            data.put_8(clampi(roundi(gain*128),0,255))
    return true

func bake_bank():
    var path=ProjectSettings.get_setting("dumlet/lighting/bank","res://assets/tide.mesh")
    if not FileAccess.file_exists(path):
        data.put_16(0)
        return true
    var bank=FileAccess.open(path,FileAccess.READ)
    if not bank or models>96: return invalid("invalid lighting bank")
    data.put_16(models)
    var faces=0
    for id in models:
        var n=bank.get_16()
        var count=bank.get_16()
        var has_uv=false
        var tw=0
        var th=0
        if n==0x5444 and count==0x314d: # "DTM1" little-endian
            n=bank.get_16()
            count=bank.get_16()
            tw=bank.get_16()
            th=bank.get_16()
            bank.get_16() # flags
            bank.get_16() # reserved
            has_uv=true
        faces+=count
        if n<1 or n>4096 or count<1 or count>8192 or faces>49152 or bank.get_position()+n*6+count*8>bank.get_length(): return invalid("invalid lighting geometry")
        var vertices=PackedVector3Array()
        for i in n:
            var v=bank.get_buffer(6)
            vertices.append(Vector3(v.decode_s16(0),v.decode_s16(2),v.decode_s16(4)))
        data.put_16(count)
        for i in count:
            var a=bank.get_16()
            var b=bank.get_16()
            var c=bank.get_16()
            bank.get_16()
            if maxi(a,maxi(b,c))>=n: return invalid("lighting face index")
            var normal=(vertices[b]-vertices[a]).cross(vertices[c]-vertices[a]).normalized().round()
            data.put_8(13+int(normal.x+normal.y*3+normal.z*9))
        if has_uv:
            var skip=count*12+tw*th*2
            if bank.get_position()+skip>bank.get_length(): return invalid("invalid lighting texture")
            bank.seek(bank.get_position()+skip)
    return true

var actors=[]
var keys={}
func export_actors(markers,id,path):
    keys={}
    var registry={}
    var targets={}
    for i in markers.size():
        var m=markers[i]
        context=path+"/"+str(m.name)
        if m.get_script()!=load("res://addons/studio_iso/marker.gd"): return invalid("expected Studio marker")
        if not m.actor_id: continue
        if m.actor_id<1 or m.actor_id>32767 or registry.has(m.actor_id): return invalid("invalid or duplicate actor ID")
        registry[m.actor_id]=i
        if m.kind==2 and m.gate: targets[m.actor_id]=i
    for i in markers.size():
        var m=markers[i]
        context=path+"/"+str(m.name)
        if not m.get_child_count():
            if m.overrides: return invalid("orphan Dumlet overrides")
            continue
        var node=m.get_child(0)
        var schema=m.Actor.schema(m)
        if m.kind!=5 or m.get_child_count()!=1 or node is not Node3D or node.get_child_count() or node.transform!=Transform3D.IDENTITY or not m.actor_id or schema.is_empty():
            return invalid("expected NPC with Actor ID and one untransformed @node3d child")
        if schema.fields.size()>16: return invalid("maximum 16 actor fields")
        for name in m.overrides:
            var pair=m.overrides[name]
            if not schema.fields.has(name) or typeof(pair)!=TYPE_ARRAY or pair.size()!=2 or pair[0]!=schema.fields[name].tag or typeof(pair[1])!=schema.fields[name].info.type:
                return invalid("unknown or changed Dumlet field "+name)
        var values=[]
        var refs=0
        for name in schema.fields:
            var tag=schema.fields[name].tag
            var value=m.get("actor/"+name)
            if tag=="fixed":
                if not is_finite(value) or absf(value)>14: return invalid("invalid fixed "+name)
                value=roundi(value*16)
            if tag=="gate":
                if not targets.has(value): return invalid("missing gate reference "+name)
                keys[value]=true
                refs |= 1<<values.size()
            if tag.begins_with("enum=") and (value<0 or value>=tag.substr(5).split(",").size()): return invalid("invalid enum "+name)
            if int(value)<-2147483648 or int(value)>2147483647: return invalid("int overflow "+name)
            values.append(int(value))
        actors.append({"scene":id,"path":context,"id":m.actor_id,"index":i,"source":schema.source,"class":schema["class"],"fields":schema.fields.keys(),"values":values,"refs":refs,"targets":targets})
    return true
