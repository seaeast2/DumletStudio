@tool
extends Node3D

enum Kind { PLAYER, FLOOR, BOX, ENEMY, BOSS, NPC, TRIGGER, EXIT, PROP, EMITTER, POINT_LIGHT }
@export var kind: Kind = Kind.PROP:
    set(v):
        kind = v
        notify_property_list_changed()
        update_shape()
const LodView=preload("lod_view.gd")
@export_group("LOD","lod_")
@export_enum("Auto","Original","Medium","Far") var lod_mode:int=0:
    set(v):
        lod_mode=v
        update_shape()
@export_enum("Far","Medium","Original") var lod_minimum:int=0:
    set(v):
        lod_minimum=v
        update_shape()
@export_range(1,160) var lod_preview_pixels:int=48:
    set(v):
        lod_preview_pixels=v
        update_shape()
@export_group("")
@export var cast_contact: bool = true
@export var receive_contact: bool = true
@export_group("Point Light","lamp_")
@export_range(0.5,8,0.0625) var lamp_radius: float = 5.5:
    set(v):
        lamp_radius=v
        update_shape()
@export var lamp_color: Color = Color("ff842e"):
    set(v):
        lamp_color=v
        update_shape()
@export_range(0,255) var lamp_power: int = 186:
    set(v):
        lamp_power=v
        update_shape()
@export_range(0,64) var lamp_flicker: int = 14
@export var lamp_dynamic: bool = true
@export_group("Particles", "fx_")
@export_enum("World","Torch","Hand","Blade tip","Bow string","Right foot","Left foot") var fx_anchor: int = 0:
    set(v):
        fx_anchor=v
        notify_property_list_changed()
        update_shape()
@export_enum("Point","Ring","Cone") var fx_shape: int = 2:
    set(v):
        fx_shape = v
        update_shape()
@export_enum("World","Local") var fx_space: int = 0:
    set(v):
        fx_space = v
        update_shape()
@export_range(0,80) var fx_rate: int = 32:
    set(v):
        fx_rate = v
        update_shape()
@export_range(0,48) var fx_burst: int = 6:
    set(v):
        fx_burst = v
        update_shape()
@export_range(1,100) var fx_lifetime_ticks: int = 18:
    set(v):
        fx_lifetime_ticks = v
        update_shape()
@export_range(0,128) var fx_min_speed: int = 12:
    set(v):
        fx_min_speed = v
        update_shape()
@export_range(0,128) var fx_max_speed: int = 30:
    set(v):
        fx_max_speed = v
        update_shape()
@export_range(-16,16) var fx_gravity: int = -1:
    set(v):
        fx_gravity = v
        update_shape()
@export_range(0,16) var fx_start_size: int = 6:
    set(v):
        fx_start_size = v
        update_shape()
@export_range(0,16) var fx_end_size: int = 1:
    set(v):
        fx_end_size = v
        update_shape()
@export var fx_start_color: Color = Color("ff8c1f68"):
    set(v):
        fx_start_color = v
        update_shape()
@export var fx_end_color: Color = Color("e6290900"):
    set(v):
        fx_end_color = v
        update_shape()
@export_enum("Alpha","Add") var fx_blend: int = 1:
    set(v):
        fx_blend = v
        update_shape()
@export_range(0,3) var fx_priority: int = 0:
    set(v):
        fx_priority = v
        update_shape()
@export var fx_trail: bool = false:
    set(v):
        fx_trail = v
        update_shape()
@export_range(0,255) var fx_seed: int = 23:
    set(v):
        fx_seed = v
        update_shape()
@export_range(0,100) var fx_preview_tick: int = 16:
    set(v):
        fx_preview_tick = v
        update_shape()
@export_group("")
@export var area: Vector2 = Vector2(2, 2):
    set(v):
        area = v
        update_shape()
@export_enum("Paving", "Earth", "Water", "Brick") var surface: int = 0:
    set(v):
        surface = v
        update_shape()
@export_enum("Rectangle","Circle","Segment X","Segment Z") var sensor_shape: int = 0:
    set(v):
        sensor_shape=v
        notify_property_list_changed()
        update_shape()
@export_range(0,14,0.0625) var radius: float = 0:
    set(v):
        radius=v
        update_shape()
@export_range(-8,7.9375,0.0625) var base_y: float = 0:
    set(v):
        base_y=v
        update_shape()
@export_range(0.0625,15.9375,0.0625) var collision_height: float = 1.5:
    set(v):
        collision_height=v
        update_shape()
@export_flags("Wall","Player","Enemy","Shot","Sensor") var collision_layer: int = 0
@export_flags("Wall","Player","Enemy","Shot","Sensor") var collision_mask: int = 31
@export_range(0, 15) var gate: int = 0
@export_enum("A","B","C","D") var enemy: int = 0:
    set(value):
        enemy=value
        update_shape()
@export_range(1, 3) var wave: int = 1
@export_range(1, 8) var count: int = 1
@export_range(0, 30000) var hp: int = 0
@export_enum("Auto:-1","A:0","B:1","C:2","D:3","E:4") var boss: int = -1
@export_enum("Auto:-1","A:0","B:1","C:2","D:3","E:4","F:5","G:6","H:7") var pattern: int = -1
@export_range(1, 95) var model: int = 10:
    set(v):
        model = v
        update_shape()
@export_range(1, 128) var height: int = 36:
    set(v):
        height = v
        update_shape()
@export_enum("A","B","C") var preview_class: int = 0:
    set(v):
        preview_class = v
        update_shape()
@export_enum("Auto","A","B","C","Legacy") var clip_set: int = 0:
    set(v):
        clip_set = v
        update_shape()
@export_enum("Idle","Walk","Attack","Skill","Hit","Die","Dash") var preview_action: int = 1:
    set(v):
        preview_action = v
        update_shape()
@export_range(0,100) var preview_percent: int = 25:
    set(v):
        preview_percent = v
        update_shape()
@export var message: String = "Follow the tide"
@export_enum("Open gate","Give XP") var effect: int = 0
@export_range(1, 100) var value: int = 1
@export_range(0, 32767) var destination: int = 0
@export var optional: bool = false
@export var automatic_position: bool = false

const COLLIDERS=[Kind.PLAYER,Kind.BOX,Kind.ENEMY,Kind.BOSS,Kind.NPC,Kind.TRIGGER]
const PROPERTIES = {
    "sensor_shape":[Kind.TRIGGER], "radius":[Kind.PLAYER,Kind.ENEMY,Kind.BOSS,Kind.NPC,Kind.TRIGGER],
    "base_y":COLLIDERS, "collision_height":COLLIDERS,
    "collision_layer":COLLIDERS,"collision_mask":COLLIDERS,
    "preview_action":[Kind.PLAYER], "preview_percent":[Kind.PLAYER],
    "preview_class":[Kind.PLAYER], "clip_set":[Kind.PLAYER],
    "area":[Kind.FLOOR,Kind.BOX,Kind.TRIGGER], "surface":[Kind.FLOOR],
    "gate":[Kind.BOX], "enemy":[Kind.ENEMY], "wave":[Kind.ENEMY], "count":[Kind.ENEMY],
    "hp":[Kind.ENEMY,Kind.BOSS], "boss":[Kind.BOSS], "pattern":[Kind.BOSS],
    "model":[Kind.NPC,Kind.PROP], "height":[Kind.NPC,Kind.PROP], "message":[Kind.NPC],
    "effect":[Kind.TRIGGER], "value":[Kind.TRIGGER], "destination":[Kind.EXIT],
    "optional":[Kind.EXIT], "automatic_position":[Kind.EXIT]
}
const Actor=preload("actor.gd")
@export_range(0,32767) var actor_id:int=0
@export_storage var overrides:Dictionary={}

func _get_property_list():
    var result=[]
    if kind in COLLIDERS:
        result.append({"name":"body_mode","type":TYPE_STRING,"usage":PROPERTY_USAGE_EDITOR|PROPERTY_USAGE_READ_ONLY})
    for field in Actor.schema(self).get("fields",{}).values():
        result.append(field.info)
    return result

func _get(key):
    if key=="body_mode":
        if kind in [Kind.NPC,Kind.TRIGGER]: return "Static sensor"
        return "Static solid" if kind==Kind.BOX else "Moving circle"
    if str(key).begins_with("actor/"):
        var field=str(key).substr(6)
        var spec=Actor.schema(self).get("fields",{}).get(field)
        if spec: return overrides.get(field,[spec.tag,spec.default])[1]

func _set(key,value):
    if not str(key).begins_with("actor/"): return false
    var field=str(key).substr(6)
    var spec=Actor.schema(self).get("fields",{}).get(field)
    if not spec: return false
    overrides=overrides.duplicate(true)
    if spec.default==value: overrides.erase(field)
    else: overrides[field]=[spec.tag,value]
    return true

func _property_can_revert(key):
    return str(key).begins_with("actor/") and overrides.has(str(key).substr(6))

func _property_get_revert(key):
    if _property_can_revert(key): return Actor.schema(self).fields[str(key).substr(6)].default

func _validate_property(property: Dictionary):
    var key = str(property.name)
    if key=="model":
        property.hint_string="1,%d" % maxi(1,int(ProjectSettings.get_setting("dumlet/editor/models",64))-1)
    var labels={"preview_class":"classes","enemy":"enemies","boss":"bosses","pattern":"patterns"}
    if labels.has(key):
        property.hint_string=ProjectSettings.get_setting("dumlet/editor/"+labels[key],property.hint_string)
    if key=="clip_set":
        property.hint_string="Auto,"+str(ProjectSettings.get_setting("dumlet/editor/classes","A,B,C"))+",Legacy"
    if key=="actor_id" and kind not in [Kind.NPC,Kind.BOX]:
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if key.begins_with("lod_") and kind not in [Kind.NPC,Kind.PROP]:
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if key=="cast_contact" and kind not in [Kind.PLAYER,Kind.ENEMY,Kind.BOSS,Kind.PROP,Kind.NPC,Kind.BOX]:
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if key=="receive_contact" and kind!=Kind.FLOOR:
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if key.begins_with("lamp_") and not is_lamp():
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if key.begins_with("fx_") and kind!=Kind.EMITTER:
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if kind==Kind.TRIGGER and ((key=="radius" and sensor_shape!=1) or (key=="area" and sensor_shape==1)):
        property.usage &= ~PROPERTY_USAGE_EDITOR
    if PROPERTIES.has(key) and not kind in PROPERTIES[key]:
        property.usage &= ~PROPERTY_USAGE_EDITOR

func _enter_tree():
    # Godot can detach an inactive tab before its deferred preview runs.
    if Engine.is_editor_hint() and not get_node_or_null("_StudioPreview"):
        update_shape()

func _ready():
    if Engine.is_editor_hint() and get_parent() and kind in [Kind.NPC,Kind.BOX]:
        var used={}
        for n in get_parent().get_children():
            if n==self: break
            if n.get_script()==get_script() and n.actor_id: used[n.actor_id]=true
        if used.has(actor_id):
            for n in get_parent().get_children():
                if n.get_script()==get_script(): used[n.actor_id]=true
            actor_id=1
            while used.has(actor_id): actor_id+=1
        notify_property_list_changed()
    set_notify_local_transform(true)
    update_shape()

func _notification(what):
    if what==NOTIFICATION_CHILD_ORDER_CHANGED and kind==Kind.NPC and is_inside_tree() and Engine.is_editor_hint():
        notify_property_list_changed.call_deferred()
    if what==NOTIFICATION_LOCAL_TRANSFORM_CHANGED and kind in [Kind.EMITTER,Kind.POINT_LIGHT]:
        update_shape()

var pending_preview=false
func update_shape():
    if is_inside_tree() and Engine.is_editor_hint():
        update_configuration_warnings()
        if not pending_preview:
            pending_preview=true
            rebuild.call_deferred()

# Preview the same default idle clip as the native marker pass.
func preview_npc(view,rig_path):
    if rig_path=="" or not ResourceLoader.exists(rig_path): return false
    var actor=load(rig_path).instantiate()
    var player=actor.find_child("*AnimationPlayer*",true,false)
    var clip=ProjectSettings.get_setting("dumlet/editor/clips",["a","b","c"])[0]+"_idle"
    var found=false
    for m in actor.find_children("Model*","MeshInstance3D"):
        m.visible=m.name==("Model%d"%model)
        if m.visible: found=true
    if not found or not player or not player.has_animation(clip):
        actor.free()
        return false
    actor.scale=Vector3.ONE*height/16.0
    view.add_child(actor)
    player.play(clip)
    return true

func preview_mesh_id() -> int:
    if kind==Kind.PLAYER:
        return ProjectSettings.get_setting("dumlet/editor/player_mesh",-1)
    if kind==Kind.BOSS:
        return ProjectSettings.get_setting("dumlet/editor/boss_mesh",-1)
    if kind==Kind.ENEMY:
        var meshes=ProjectSettings.get_setting("dumlet/editor/enemy_meshes",[])
        var per_stage=ProjectSettings.get_setting("dumlet/editor/stage_enemy_meshes",{})
        if not per_stage.is_empty() and get_parent():
            meshes=per_stage.get(str(get_parent().get("stage_id")),meshes)
        if enemy>=0 and enemy<meshes.size(): return meshes[enemy]
    return -1

func rebuild():
    pending_preview=false
    if not is_inside_tree(): return
    var old = get_node_or_null("_StudioPreview")
    if old: old.free()
    var view = MeshInstance3D.new()
    view.name = "_StudioPreview"
    var suffix_lod=""
    var rig_path=str(ProjectSettings.get_setting("dumlet/editor/rig",""))
    var path = "res://models/m%d.res" % model
    var preview_id=preview_mesh_id()
    var preview_path="res://models/m%d.res"%preview_id
    if is_lamp() and lamp_error()=="":
        var light=OmniLight3D.new()
        light.omni_range=lamp_radius
        light.light_color=lamp_color
        light.light_energy=lamp_power/60.0
        view.add_child(light)
    if kind==Kind.POINT_LIGHT:
        var bulb=SphereMesh.new()
        bulb.radius=0.12
        bulb.height=0.24
        var glow=StandardMaterial3D.new()
        glow.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        glow.albedo_color=lamp_color
        bulb.material=glow
        view.mesh=bulb
    elif kind==Kind.EMITTER:
        preview_particles(view)
    elif preview_id>=0 and ResourceLoader.exists(preview_path):
        view.mesh=load(preview_path)
        view.scale=Vector3.ONE*maxf(0.5,radius)
        view.position.y=0.4
        if kind==Kind.PLAYER: view.rotation.y=PI
    elif kind==Kind.PLAYER and clip_set!=4 and rig_path!="" and ResourceLoader.exists(rig_path):
        var actor=load(rig_path).instantiate()
        var model_id=ProjectSettings.get_setting("dumlet/editor/actor_models",[0,0,0])[clampi(preview_class,0,2)]
        var job=preview_class if clip_set==0 else clip_set-1
        var prefix=ProjectSettings.get_setting("dumlet/editor/clips",["a","b","c"])[clampi(job,0,2)]
        var suffix=["idle","walk","attack","skill","hit","die","dash"][clampi(preview_action,0,6)]
        var clip=prefix+"_"+suffix
        var player=actor.find_child("*AnimationPlayer*",true,false)
        for m in actor.find_children("Model*","MeshInstance3D"):
            m.visible=m.name==("Model%d"%model_id)
        view.add_child(actor)
        actor.scale=Vector3.ONE*39.0/16.0
        if player and player.has_animation(clip):
            player.play(clip)
            player.seek(player.get_animation(clip).length*preview_percent/100.0,true)
            player.pause()
    elif kind==Kind.NPC and lod_mode==0 and preview_npc(view,rig_path):
        pass
    elif kind in [Kind.NPC,Kind.PROP] and ResourceLoader.exists(path):
        var detail=LodView.preview(model,lod_mode,lod_minimum,lod_preview_pixels)
        view.mesh=detail[2] if detail[2] else load(path)
        if detail[1]:
            suffix_lod="  LOD%d  %d tri"%[detail[0],detail[1]]
        view.scale = Vector3.ONE * height / 16.0
    else:
        var shape = BoxMesh.new()
        var center_y = 0.5
        if kind in [Kind.FLOOR,Kind.BOX,Kind.TRIGGER]:
            var tall=collision_height if kind==Kind.BOX else 0.08
            if kind==Kind.TRIGGER and sensor_shape==1:
                shape=CylinderMesh.new()
                shape.height=tall
                shape.top_radius=radius if radius>0 else 1
                shape.bottom_radius=shape.top_radius
            else:
                shape.size=Vector3(0.04 if kind==Kind.TRIGGER and sensor_shape==3 else maxf(area.x,0.01),tall,0.04 if kind==Kind.TRIGGER and sensor_shape==2 else maxf(area.y,0.01))
            center_y=tall/2+(base_y if kind!=Kind.FLOOR else 0.0)
        else:
            shape.size = Vector3(1,2 if kind==Kind.BOSS else 1,1)
            center_y=shape.size.y/2
        var mat = StandardMaterial3D.new()
        mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
        var colors = [Color.CYAN,Color.LIGHT_BLUE,Color.ORANGE_RED,Color.ORANGE,Color.RED,
                      Color.WHITE,Color.LIME_GREEN,Color.GOLD,Color.GRAY]
        if kind==Kind.FLOOR:
            colors[kind]=[Color.GRAY,Color.SANDY_BROWN,Color.DODGER_BLUE,Color.INDIAN_RED][clampi(surface,0,3)]
        mat.albedo_color = Color(colors[clampi(kind,0,8)],0.55)
        if kind==Kind.FLOOR and get_parent().get("runtime_view"):
            mat.albedo_color.a=0.01
        shape.material = mat
        view.mesh = shape
        view.position.y = center_y + (0.1 if kind==Kind.TRIGGER else 0.0)
    # Editor-only volumes and captions stay out of the game-camera comparison.
    if kind in [Kind.FLOOR,Kind.BOX,Kind.TRIGGER,Kind.EXIT,Kind.BOSS,Kind.ENEMY,Kind.POINT_LIGHT]:
        view.layers=1<<19
    add_child(view,false,Node.INTERNAL_MODE_BACK)
    var caption = Label3D.new()
    caption.layers=1<<19
    caption.text = str(name)+suffix_lod
    caption.billboard = BaseMaterial3D.BILLBOARD_ENABLED
    caption.fixed_size = true
    caption.pixel_size = 0.00095/view.scale.y
    caption.no_depth_test = true
    caption.position.y = (0.2 if kind in [Kind.FLOOR,Kind.TRIGGER] else 1.6)/view.scale.y
    view.add_child(caption)

func fx_error() -> String:
    if fx_anchor<0 or fx_anchor>6: return "Invalid particle anchor"
    if fx_anchor==1 and position.y<0.0625: return "Torch height must be at least 0.0625"
    if not is_finite(position.y) or position.y<0 or position.y>8: return "Emitter Y must be 0..8"
    if fx_lifetime_ticks<1 or fx_lifetime_ticks>100: return "Particle lifetime must be 1..100 ticks"
    if fx_rate<0 or fx_rate>80 or fx_burst<0 or fx_burst>48 or fx_rate+fx_burst==0: return "Invalid particle rate or burst"
    if fx_min_speed<0 or fx_max_speed>128 or fx_min_speed>fx_max_speed or absi(fx_gravity)>16: return "Invalid particle motion"
    if mini(fx_start_size,fx_end_size)<0 or maxi(fx_start_size,fx_end_size)>16: return "Invalid particle size"
    if fx_shape not in [0,1,2] or fx_space not in [0,1] or fx_blend not in [0,1] or fx_priority<0 or fx_priority>3 or fx_seed<0 or fx_seed>255: return "Invalid particle mode"
    for color in [fx_start_color,fx_end_color]:
        if color!=color.clamp(): return "Invalid particle color"
    return ""

func _get_configuration_warnings() -> PackedStringArray:
    if is_lamp() and lamp_error()!="": return [lamp_error()]
    if kind==Kind.EMITTER and fx_error()!="": return [fx_error()]
    return []

func fx_bytes() -> PackedByteArray:
    var data=PackedByteArray([fx_shape,fx_space,fx_rate,fx_burst,fx_lifetime_ticks,fx_min_speed,fx_max_speed,fx_gravity&255,fx_blend,fx_priority,int(fx_trail),fx_seed])
    for i in 8:
        var t=i/7.0
        var c=fx_start_color.lerp(fx_end_color,t)
        data.append_array(PackedByteArray([roundi(lerpf(fx_start_size,fx_end_size,t)),c.r8,c.g8,c.b8,c.a8]))
    data.resize(64)
    return data

func preview_particles(view):
    if fx_error()!="": return
    if fx_anchor==1 and ResourceLoader.exists("res://models/m12.res"):
        var torch=MeshInstance3D.new()
        torch.mesh=load("res://models/m12.res")
        torch.scale=Vector3.ONE*position.y
        torch.position.y=-position.y
        view.add_child(torch)
    var data=fx_bytes()
    var rng=fx_seed
    var phase=0
    var sine=[0,6,11,15,16,15,11,6,0,-6,-11,-15,-16,-15,-11,-6]
    var shown=0
    for step in clampi(fx_preview_tick,0,100)+1:
        phase+=fx_rate
        var count=int(phase/20)+(fx_burst if step==0 else 0)
        phase%=20
        for j in count:
            rng=(rng*1664525+1013904223)&0xffffffff
            var angle=(rng>>8)&15
            rng=(rng*1664525+1013904223)&0xffffffff
            var speed=fx_min_speed+(rng>>8)%(1+fx_max_speed-fx_min_speed)
            var age=fx_preview_tick-step
            if age>=fx_lifetime_ticks or age<0: continue
            var radial=int(speed/4) if fx_shape==2 else speed
            var offset=6 if fx_shape==1 else 0
            var x=sine[angle]
            var z=sine[(angle+4)&15]
            var y=age*(int(speed/3) if fx_shape==1 else speed)-fx_gravity*age*(age-1)/2
            var point=Vector3(x*offset+age*int(x*radial/16),y,z*offset+age*int(z*radial/16))/256
            var k=12+5*int(age*8/fx_lifetime_ticks)
            if not data[k] or not data[k+4]: continue
            var particle=MeshInstance3D.new()
            var quad=QuadMesh.new()
            quad.size=Vector2.ONE*data[k]/16.0
            if fx_trail: quad.size.y=maxf(quad.size.y,speed/256.0)
            var mat=StandardMaterial3D.new()
            mat.billboard_mode=BaseMaterial3D.BILLBOARD_ENABLED
            mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
            mat.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
            if fx_blend: mat.blend_mode=BaseMaterial3D.BLEND_MODE_ADD
            mat.albedo_color=Color8(data[k+1],data[k+2],data[k+3],data[k+4])
            quad.material=mat
            particle.mesh=quad
            particle.position=point
            view.add_child(particle)
            shown+=1
            if shown>=128: return

func is_lamp():
    return kind==Kind.POINT_LIGHT or (kind==Kind.EMITTER and fx_anchor==1)

func lamp_error():
    if not is_finite(lamp_radius) or lamp_radius<0.5 or lamp_radius>8 or position.y<0 or position.y>8: return "Invalid lamp radius or height"
    if lamp_color!=lamp_color.clamp() or lamp_power<0 or lamp_power>255 or lamp_flicker<0 or lamp_flicker>64: return "Invalid lamp settings"
    return ""

func lamp_payload():
    var bytes=fx_bytes() if kind==Kind.EMITTER else PackedByteArray()
    bytes.resize(64)
    var values=[roundi(lamp_radius*16),lamp_color.r8,lamp_color.g8,lamp_color.b8,lamp_power,lamp_flicker,int(lamp_dynamic)]
    for i in values.size(): bytes[52+i]=values[i]
    return bytes
