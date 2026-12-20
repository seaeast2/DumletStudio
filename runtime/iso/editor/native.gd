@tool
extends EditorPlugin

const LEVEL = preload("level.gd")
const MARKER = preload("marker.gd")
const DIR = "res://levels/"
var menu: PopupMenu

func _enter_tree():
    menu = PopupMenu.new()
    menu.add_item("Play on PC",0)
    menu.add_item("Build Caanoo ZIP",1)
    if ProjectSettings.get_setting("dumlet/editor/deploy",false):
        menu.add_item("Deploy to Caanoo",8)
    if not DirAccess.dir_exists_absolute("res://levels"):
        menu.id_pressed.connect(action)
        add_tool_submenu_item("Dumlet 3D",menu)
        return
    menu.add_separator()
    menu.add_item("New Level",2)
    menu.add_item("Duplicate Current Level",3)
    menu.add_item("Play Current Level",4)
    menu.add_item("Validate Levels",5)
    menu.add_item("Lighting Preview",7)
    if ProjectSettings.get_setting("dumlet/physics/debug_preview",false):
        menu.add_item("Play with Colliders",6)
    menu.add_separator()
    for k in MARKER.Kind:
        menu.add_item("Add "+k.capitalize(),10+MARKER.Kind[k])
    menu.id_pressed.connect(action)
    add_tool_submenu_item("Dumlet 3D",menu)
    print("Dumlet Studio native 3D tools ready")

func _exit_tree():
    remove_tool_menu_item("Dumlet 3D")

func action(id: int):
    if id==8: return build("deploy")
    if id==0: return build("run")
    if id==1: return build("package")
    if id==5: return build("levels-check")
    var root = EditorInterface.get_edited_scene_root()
    if id==2:
        create_level(null)
        return
    if not root or root.get_script()!=LEVEL:
        push_error("Open a scene in levels/ first")
        return
    if id==3:
        create_level(root)
    elif id in [4,6,7]:
        if EditorInterface.save_scene()==OK: build({4:"level-run",6:"level-debug",7:"light-preview"}[id],root.stage_id)
    else:
        var n = MARKER.new()
        n.kind = id-10
        n.model = clampi(n.model,1,int(ProjectSettings.get_setting("dumlet/editor/models",64))-1)
        if n.kind==MARKER.Kind.POINT_LIGHT: n.position.y=1.5
        n.name = MARKER.Kind.keys()[id-10].capitalize()
        var history = get_undo_redo()
        history.create_action("Add Dumlet "+n.name)
        history.add_do_method(root,"add_child",n,true)
        history.add_do_method(n,"set_owner",root)
        history.add_do_reference(n)
        history.add_undo_method(root,"remove_child",n)
        history.commit_action()
        EditorInterface.get_selection().clear()
        EditorInterface.get_selection().add_node(n)

func create_level(source):
    DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
    var index = 1
    for file in DirAccess.get_files_at(DIR):
        if not file.ends_with(".tscn"): continue
        var resource = load(DIR+file)
        if not resource: return
        var item = resource.instantiate()
        if item.get_script()==LEVEL: index = maxi(index,item.stage_id+1)
        item.free()
    var path = DIR+"stage_%03d.tscn"%index
    if FileAccess.file_exists(path) or index>32767:
        push_error("Cannot allocate "+path)
        return
    var scene = PackedScene.new()
    var root
    if source:
        if scene.pack(source)!=OK: return
        root = scene.instantiate()
    else:
        root = LEVEL.new()
        for k in [MARKER.Kind.PLAYER, MARKER.Kind.BOSS, MARKER.Kind.EXIT]:
            var n = MARKER.new()
            n.name = MARKER.Kind.keys()[k].capitalize()
            n.kind = k
            n.position.z = 4 if k==0 else (-5 if k==4 else -9)
            root.add_child(n)
            n.owner = root
    root.stage_id = index
    root.name = "Stage%03d"%index
    root.stage_title = "Port %03d"%index
    var result = PackedScene.new()
    var ok = result.pack(root)==OK and ResourceSaver.save(result,path)==OK
    root.free()
    if ok:
        EditorInterface.get_resource_filesystem().scan()
        EditorInterface.open_scene_from_path(path)
    else:
        push_error("Could not create "+path)

func build(target: String,stage: int=0):
    var root := ProjectSettings.globalize_path("res://")
    var args = ["-C",root,target]
    if stage: args.append("STAGE=%d"%stage)
    var pid := OS.create_process("make",args)
    if pid < 0: push_error("Could not start make")
    else: print("Dumlet Studio: make ",target," PID ",pid," (see terminal for build output)")
