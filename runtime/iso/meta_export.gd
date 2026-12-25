extends SceneTree

# Export Camera3D and custom "stage_meta" Node3D children from res://levels/*.tscn
# into DST1 binary format (stage_meta.bin), leaving DLV3 untouched.
#
# Header: "DST1" (4) + u16 stage_count + u16 entry_count
# Stage (24 bytes): i16 stage_id, cam_valid, cam_x, cam_y, cam_z, cam_yaw, cam_pitch, cam_fov, cam_near, cam_far, u16 first, u16 count
# Entry (16 bytes): i16 kind, x, y, z, p0, p1, p2, p3

const SCALE = 16.0

func _init():
    var args = OS.get_cmdline_user_args()
    if args.size() < 2:
        printerr("Usage: meta_export.gd <levels_dir> <out_bin>")
        quit(1)
        return
    var dir_path = args[0]
    var out_path = args[1]
    var dir = DirAccess.open(dir_path)
    if not dir:
        printerr("Cannot open levels dir: ", dir_path)
        quit(1)
        return
    var files = []
    dir.list_dir_begin()
    var name = dir.get_next()
    while name != "":
        if not dir.current_is_dir() and name.ends_with(".tscn"):
            files.append(dir_path.path_join(name))
        name = dir.get_next()
    files.sort()

    var stages = []
    var entries = []
    for path in files:
        var scene = load(path)
        if not scene:
            continue
        var root = scene.instantiate()
        if not root:
            continue
        var sid = int(root.get("stage_id")) if root.get("stage_id") != null else 0
        if sid <= 0:
            root.free()
            continue
        var cam_valid = 0
        var cam_x = 0; var cam_y = 0; var cam_z = 0
        var cam_yaw = 0; var cam_pitch = 0
        var cam_fov = 50; var cam_near = 12; var cam_far = 1600
        var first = entries.size()
        for child in root.get_children():
            if child is Camera3D and cam_valid == 0:
                cam_valid = 1
                cam_x = clampi(roundi(child.position.x * SCALE), -32000, 32000)
                cam_y = clampi(roundi(child.position.y * SCALE), -32000, 32000)
                cam_z = clampi(roundi(child.position.z * SCALE), -32000, 32000)
                cam_yaw = clampi(roundi(child.rotation_degrees.y * 2.0), -720, 720)
                cam_pitch = clampi(roundi(child.rotation_degrees.x * 2.0), -180, 180)
                cam_fov = clampi(roundi(child.fov), 20, 120)
                cam_near = clampi(roundi(child.near * SCALE), 4, 2000)
                cam_far = clampi(roundi(child.far * SCALE), cam_near + 32, 32000)
            elif child.is_in_group("stage_meta"):
                var kind = int(child.get_meta("kind", 0))
                if kind <= 0:
                    continue
                var x = clampi(roundi(child.position.x * SCALE), -32000, 32000)
                var y = clampi(roundi(child.position.y * SCALE), -32000, 32000)
                var z = clampi(roundi(child.position.z * SCALE), -32000, 32000)
                var p0 = int(child.get_meta("p0", 0))
                var p1 = int(child.get_meta("p1", 0))
                var p2 = int(child.get_meta("p2", 0))
                var p3 = int(child.get_meta("p3", 0))
                entries.append([kind, x, y, z, p0, p1, p2, p3])
        var count = entries.size() - first
        stages.append([sid, cam_valid, cam_x, cam_y, cam_z, cam_yaw, cam_pitch, cam_fov, cam_near, cam_far, first, count])
        root.free()

    var buf = StreamPeerBuffer.new()
    buf.big_endian = false
    buf.put_data("DST1".to_ascii_buffer())
    buf.put_16(stages.size())
    buf.put_16(entries.size())
    for s in stages:
        for v in s:
            buf.put_16(v)
    for e in entries:
        for v in e:
            buf.put_16(v)
    var out = FileAccess.open(out_path, FileAccess.WRITE)
    if not out:
        printerr("Cannot write ", out_path)
        quit(1)
        return
    out.store_buffer(buf.data_array)
    out.close()
    print("DST1 stages=%d entries=%d bytes=%d" % [stages.size(), entries.size(), buf.data_array.size()])
    quit(0)
