extends Node

# F5 uses a no-input DVM capture. The native player handles live input.
var frames: Array[Vector3] = []
var objects: Array[Node2D] = []
var origins: Array[Vector2] = []
var camera: Camera3D
var tick := 0.0

func _ready() -> void:
    var id := String(name).to_lower()
    var file := FileAccess.open("res://" + id + ".track", FileAccess.READ)
    if not file:
        push_error("Missing motion track. Run ./cloudpost.sh check")
        return
    while not file.eof_reached():
        var xyz := file.get_line().split(" ", false)
        if xyz.size() == 3:
            frames.append(Vector3(int(xyz[0]), int(xyz[1]), int(xyz[2])))
    for part in get_children():
        if part is Node2D and part.has_meta("motion"):
            objects.append(part)
            origins.append(part.position)
        elif part is Camera3D:
            camera = part
    if frames.is_empty():
        push_error("Empty DVM track")
        return
    apply_pose(frames[0])

func apply_pose(pose: Vector3) -> void:
    if camera:
        var spin := Basis(Vector3.BACK, deg_to_rad(pose.z)) * Basis(Vector3.RIGHT, deg_to_rad(pose.y)) * Basis(Vector3.UP, deg_to_rad(pose.x))
        camera.transform = Transform3D(spin.inverse(), spin.inverse() * Vector3(0, 0, 9.4))
        camera.fov = rad_to_deg(2.0 * atan(120.0 / 300.0))
    for i in objects.size():
        var offset := Vector2(pose.x, pose.y)
        if objects[i].get_meta("motion") == 2:
            offset = Vector2(floor((64 - absf(fmod(pose.z, 128.0) - 64)) / 4.0) - 8, 0)
        objects[i].position = origins[i] + offset

func _process(delta: float) -> void:
    if frames.is_empty():
        return
    tick = fmod(tick + delta * 30.0, frames.size())
    apply_pose(frames[int(tick)])

func _unhandled_key_input(event: InputEvent) -> void:
    if event is InputEventKey and event.pressed and not event.echo:
        if event.keycode == KEY_TAB:
            var scenes := ["Dawn", "Flight", "Moonwake", "Starcatch"]
            var next_id: String = scenes[(scenes.find(String(name)) + 1) % scenes.size()]
            get_tree().change_scene_to_file("res://" + next_id.to_lower() + ".tscn")
        if event.keycode == KEY_ESCAPE:
            get_tree().quit()
