# Use an actual rendering backend; --headless has no viewport pixels.
extends SceneTree

func _initialize() -> void:
    run.call_deferred()

func run() -> void:
    var dest := OS.get_cmdline_user_args()[0]
    for id in ["dawn", "flight", "moonwake", "starcatch"]:
        if change_scene_to_file("res://" + id + ".tscn") != OK:
            quit(1)
            return
        var first: Image
        for i in range(32):
            await RenderingServer.frame_post_draw
            if i != 2 and i != 31:
                continue
            var img := root.get_texture().get_image()
            if not img or img.get_size() != Vector2i(320, 240):
                push_error("Expected 320x240")
                quit(1)
                return
            if img.save_png(dest.path_join("%s-%d.png" % [id, i])) != OK:
                quit(1)
                return
            if first and first.get_data() == img.get_data():
                push_error("No animation in " + id)
                quit(1)
                return
            first = img
        print(id, " 320x240 animated OK")
    quit(0)
