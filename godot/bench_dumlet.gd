extends SceneTree

# Drive identical callbacks without render pacing or keyboard input.
func _initialize():
    run.call_deferred()

func run():
    var kind := OS.get_cmdline_user_args()[0]
    var count := 100 if kind == "mixed" else (1 if kind == "starcatch" else int(kind))
    var scene := Node2D.new()
    var nodes := []
    var start := Time.get_ticks_usec()
    for i in count:
        var item: Node2D
        if kind == "starcatch":
            item = load("res://starcatch.tscn").instantiate()
        else:
            item = Node2D.new()
            item.position.x = i
            item.set_script(load("res://scripts/vertical.dum" if kind == "mixed" and i % 2 else "res://scripts/mover.dum"))
        scene.add_child(item)
        nodes.append(item)
    root.add_child(scene)
    for node in nodes:
        node.set_process(false)
    var first := Time.get_ticks_usec() - start
    var samples := PackedInt64Array()
    samples.resize(1800)
    for frame in 1920:
        await process_frame
        if frame == 120:
            print("SAMPLE ", OS.get_process_id())
            OS.delay_msec(150)
        var begin := Time.get_ticks_usec()
        for item in nodes:
            item.call("_process", 1.0 / 30)
        if frame >= 120:
            samples[frame - 120] = Time.get_ticks_usec() - begin
    if kind != "starcatch":
        for i in count:
            var expected := Vector2(i, 1920) if kind == "mixed" and i % 2 else Vector2(i + 1920, 0)
            if nodes[i].position != expected:
                push_error("Unexpected position for node " + str(i))
                quit(1)
                return
    else:
        for item in nodes[0].get_children():
            if item.get_meta("motion", 0) == 4:
                print("STAR ", item.position)
                break
    var end := Time.get_ticks_usec()
    scene.free()
    print("DATA ", JSON.stringify([first, Time.get_ticks_usec() - end, Array(samples)]))
    quit()
