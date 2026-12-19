extends Node2D

# Dumlet owns the simulation. Godot just forwards keys and displays the offsets.
var child: Dictionary
var channel: FileAccess
var groups := {}
var time_left := 0.0

func _ready() -> void:
    for item in get_children():
        if item.has_meta("motion"):
            var group_id := int(item.get_meta("motion"))
            if group_id >= 3:
                if not groups.has(group_id):
                    groups[group_id] = []
                groups[group_id].append([item, item.position])
    var player := ProjectSettings.globalize_path("res://../build/cloud/offline-starcatch/player")
    child = OS.execute_with_pipe(player, ["--pipe"])
    if child.is_empty():
        push_error("Run ./cloudpost.sh check to build the Linux DVM player.")
        return
    channel = child["stdio"]
    update_pose()

func update_pose() -> void:
    var fields := channel.get_line().split(" ", false)
    if fields.size() != 58:
        push_error("DVM frame missing")
        set_process(false)
        return
    for group_id in groups:
        var index := (int(group_id) - 3) * 2
        var delta_pos := Vector2(int(fields[index]), int(fields[index + 1]))
        for part in groups[group_id]:
            part[0].position = part[1] + delta_pos

func _process(delta: float) -> void:
    if not channel:
        return
    time_left -= delta
    if time_left > 0.0:
        return
    time_left = maxf(0.0, time_left + 1.0 / 30.0)
    var key := 1 if Input.is_key_pressed(KEY_LEFT) else (2 if Input.is_key_pressed(KEY_RIGHT) else 0)
    channel.store_line(str(key))
    channel.flush()
    update_pose()

func _exit_tree() -> void:
    if channel:
        channel.store_line("-1")
        channel.flush()
        channel.close()

func _unhandled_key_input(event: InputEvent) -> void:
    if event.is_action_pressed("ui_cancel"):
        get_tree().quit()
    elif event.is_action_pressed("ui_focus_next"):
        get_tree().change_scene_to_file("res://dawn.tscn")
