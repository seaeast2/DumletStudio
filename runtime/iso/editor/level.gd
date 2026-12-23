@tool
extends Node3D

const ViewData=preload("viewport_data.gd")
var runtime_view
var stamp=-1
var cooldown=0.0
@export_range(1, 32767) var stage_id: int = 1:
    set(value):
        stage_id=value
        refresh_light()
@export var stage_title: String = "New port"
@export var use_quay: bool = true:
    set(value):
        use_quay = value
        if is_inside_tree() and Engine.is_editor_hint(): preview.call_deferred()

func _ready():
    if Engine.is_editor_hint(): preview.call_deferred()

func _process(delta):
    if not Engine.is_editor_hint(): return
    cooldown-=delta
    if cooldown>0: return
    cooldown=0.12
    var file=ViewData.path(stage_id)
    var version=FileAccess.get_modified_time(file) if FileAccess.file_exists(file) else 0
    if version!=stamp: preview()
    elif runtime_view: runtime_view.refresh(self)

# Internal nodes have no owner and are excluded from saving and export.
func preview():
    if not is_inside_tree(): return
    var old = get_node_or_null("_Backdrop")
    if old: old.free()
    var file=ViewData.path(stage_id)
    stamp=FileAccess.get_modified_time(file) if FileAccess.file_exists(file) else 0
    var env=lighting()
    var base=null
    runtime_view=null
    # A linked 3D level supplies its own terrain and camera.
    if get_node_or_null("Scenery") is Node3D: return
    # Optional project renderer for a layout drawn in a different projection.
    var preview_script=ProjectSettings.get_setting("dumlet/editor/layout_preview","")
    if preview_script!="" and ResourceLoader.exists(preview_script):
        base=load(preview_script).backdrop(stage_id)
    if stamp and not base:
        var view=ViewData.new()
        base=view.read_stage(stage_id)
        if base:
            runtime_view=view
            view.refresh(self)
    if not base:
        base=MeshInstance3D.new()
        var shape=BoxMesh.new()
        shape.size=Vector3(28,0.08,28)
        var mat=StandardMaterial3D.new()
        mat.albedo_color=Color(0.18,0.3,0.4)*env[0]
        shape.material=mat
        base.mesh=shape
        base.position.y=-0.06
        if use_quay and ResourceLoader.exists("res://quay.tscn"):
            var quay=load("res://quay.tscn").instantiate()
            for child in quay.get_children():
                if not child is MeshInstance3D or child.name=="KeeperSpawn" or child.has_meta("preview_only"):
                    child.free()
            base.add_child(quay)
    base.name="_Backdrop"
    add_child(base,false,Node.INTERNAL_MODE_BACK)
    for child in get_children():
        if child.get("kind")==1 and child.has_method("update_shape"): child.update_shape()
    var sun=DirectionalLight3D.new()
    sun.light_color=env[1]
    sun.light_energy=env[3]
    base.add_child(sun)
    if env[2].is_finite() and env[2].length()>0.001:
        sun.basis=Basis.looking_at(-env[2].normalized(),Vector3.RIGHT if absf(env[2].normalized().y)>0.99 else Vector3.UP)

@export_group("Lighting")
@export_enum("Day","Dusk","Cave","Custom") var sky: int = 0:
    set(v):
        sky=v
        notify_property_list_changed()
        refresh_light()
@export var ambient_color=Color("dbebff"):
    set(v):
        ambient_color=v
        refresh_light()
@export var sun_color=Color("fff4ce"):
    set(v):
        sun_color=v
        refresh_light()
@export var sun_direction=Vector3(-0.48,0.8,0.32):
    set(v):
        sun_direction=v
        refresh_light()
@export_range(0,2,0.05) var sun_strength=1.0:
    set(v):
        sun_strength=v
        refresh_light()
@export_range(0,100) var contact_opacity=55
@export var receive_shadows=true

func _validate_property(p):
    if sky!=3 and p.name in ["ambient_color","sun_color","sun_direction","sun_strength"]:
        p.usage &= ~PROPERTY_USAGE_EDITOR

func lighting():
    match sky:
        0: return [Color("f4faff"),Color("fff3d2"),Vector3(-0.48,0.8,0.32),1.0]
        1: return [Color("776594"),Color("ff9861"),Vector3(0.8,0.46,-0.18),0.95]
        2: return [Color("394269"),Color("83afff"),Vector3(-0.2,0.8,-0.56),0.43]
    return [ambient_color,sun_color,sun_direction,sun_strength]

func refresh_light():
    if is_inside_tree() and Engine.is_editor_hint(): preview.call_deferred()
