# godot --headless --path godot --script res://export.gd -- /absolute/output
extends SceneTree

func bake(id: String, folder: String) -> bool:
    var packed := load("res://" + id + ".tscn") as PackedScene
    if not packed:
        return false
    var scene := packed.instantiate()
    var bindings := ""
    for node in [scene] + scene.find_children("*", "", true, false):
        var script = node.get_script()
        if script and script.resource_path.ends_with(".dum"):
            bindings += "%s %s\n" % [scene.get_path_to(node), script.resource_path]
    var manifest := "res://../samples/" + id + ".nodes"
    var saved := ""
    if FileAccess.file_exists(manifest):
        saved = FileAccess.get_file_as_string(manifest)
    if bindings != saved:
        push_error("Update " + manifest + " to match the scene\n" + bindings)
        scene.free()
        return false
    var out := FileAccess.open(folder.path_join(id + ".level"), FileAccess.WRITE)
    if not out:
        scene.free()
        return false
    var count := 0
    var valid := true
    for item in scene.get_children():
        if item is Polygon2D and id in ["dawn", "moonwake", "starcatch"]:
            var poly := item as Polygon2D
            if poly.polygon.size() < 3 or poly.polygon.size() > 64:
                valid = false
                break
            var line := "P %s %d %d" % [poly.color.to_html(false), int(poly.get_meta("motion", 0)), poly.polygon.size()]
            for point in poly.polygon:
                var p: Vector2 = poly.transform * (point + poly.offset)
                line += " %d %d" % [roundi(p.x), roundi(p.y)]
            out.store_line(line)
        elif item is MeshInstance3D and id == "flight":
            var part := item as MeshInstance3D
            var box := part.mesh as BoxMesh
            var mat := part.material_override as StandardMaterial3D
            if not box or not mat:
                valid = false
                break
            var line := "B " + mat.albedo_color.to_html(false)
            for i in range(8):
                var corner := Vector3(1 if (i & 1) != 0 else -1, 1 if (i & 2) != 0 else -1, 1 if (i & 4) != 0 else -1)
                var p: Vector3 = part.transform * (corner * box.size * 0.5)
                line += " %d %d %d" % [roundi(p.x * 1000), roundi(p.y * 1000), roundi(p.z * 1000)]
            out.store_line(line)
        elif item is Camera3D or item is DirectionalLight3D:
            continue
        else:
            push_error("Unsupported node: " + str(item.name))
            valid = false
            break
        count += 1
    out.close()
    scene.free()
    print(id, ": ", count, " primitives")
    return valid and count > 0 and count <= 512

func _initialize() -> void:
    var args := OS.get_cmdline_user_args()
    if args.size() != 1 or not bake("dawn", args[0]) or not bake("flight", args[0]) or not bake("moonwake", args[0]) or not bake("starcatch", args[0]):
        quit(1)
        return
    quit(0)
