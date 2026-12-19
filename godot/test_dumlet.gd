extends SceneTree

const SNAPSHOT = "user://movers.tscn"
const SOURCE = "user://broken.dum"

func _initialize():
    run.call_deferred()

func run():
    var mode := OS.get_cmdline_user_args()[0]
    var languages := []
    for index in Engine.get_script_language_count():
        languages.append(Engine.get_script_language(index).get_class())
    print(languages)
    assert("DumletLanguage" in languages and Engine.get_script_language_count() >= 2 and GDScript.new() != null)
    match mode:
        "save":
            var scene = load("res://movers.tscn").instantiate()
            scene.get_node("A").set_script(null)
            scene.get_node("A").set_script(load("res://scripts/mover.dum"))
            var packed := PackedScene.new()
            assert(packed.pack(scene) == OK)
            assert(ResourceSaver.save(packed, SNAPSHOT) == OK)
            var text := FileAccess.get_file_as_string(SNAPSHOT)
            assert("res://scripts/mover.dum" in text and "script = ExtResource" in text)
            scene.free()
        "run":
            var scene = load(SNAPSHOT).instantiate()
            var a = scene.get_node("A")
            var b = scene.get_node("B")
            assert(a.get_script().resource_path == "res://scripts/mover.dum")
            var gd := GDScript.new()
            gd.source_code = "extends Node2D\nfunc _ready():\n    position.y = 17\n"
            assert(gd.reload() == OK)
            scene.set_script(gd)
            root.add_child(scene)
            assert(scene.position.y == 17)
            a.call("_process", 0.01)
            assert(a.position.x == 11 and b.position.x == 55)
            a.free()
            b.call("_process", 0.01)
            assert(b.position.x == 56)
            scene.free()
            test_starcatch_timing()
            await compare_starcatch()
        "cache":
            test_cache()
        "recovery":
            test_recovery()
        "lifetime":
            test_lifetime()
        "budget":
            await test_budget()
        "controls":
            assert(change_scene_to_file("res://starcatch.tscn") == OK)
            await process_frame
            await process_frame
            assert(current_scene.name == "Starcatch")
            Input.action_press("ui_focus_next")
            await process_frame
            Input.action_release("ui_focus_next")
            await process_frame
            await process_frame
            assert(current_scene.name == "Dawn")
            assert(change_scene_to_file("res://starcatch.tscn") == OK)
            await process_frame
            await process_frame
            Input.action_press("ui_cancel")
            print("controls OK")
            return
        "errors":
            var script = load("res://scripts/mover.dum").duplicate()
            for body in ["bad syntax", "while (true) {}", "node_x = node_x + count;"]:
                script.source_code = "// 이동\nint count = 0;\nvoid printf(string text); void ready(){count=2;printf(\"READY-\");}\nvoid process(int dt){" + body + "}\nvoid exit_tree(){printf(\"EXIT\\n\");}"
                assert(ResourceSaver.save(script, SOURCE) == OK)
                var edited = load(SOURCE)
                assert(edited.reload() == OK)
                assert(edited.source_code == script.source_code)
                for i in 2:
                    var node := Node2D.new()
                    node.set_script(edited)
                    root.add_child(node)
                    node.call("_process", 0.01)
                    assert(node.position.x == (2 if body.begins_with("node_x") else 0))
                    node.free()
    print(mode, " OK")
    quit()

func test_starcatch_timing():
    var game = load("res://starcatch.tscn").instantiate()
    var star
    for item in game.get_children():
        if item.get_meta("motion", 0) == 4:
            star = item
            break
    assert(star)
    var y: float = star.position.y
    root.add_child(game)
    game.call("_process", 1.0 / 60)
    assert(star.position.y == y)
    game.call("_process", 1.0 / 60)
    assert(star.position.y == y + 3)
    game.call("_process", 1.0)
    assert(star.position.y == y + 18)
    game.free()

func compare_starcatch():
    var game = load("res://starcatch.tscn").instantiate()
    var parts := {}
    for item in game.get_children():
        var group = item.get_meta("motion", 0)
        if group >= 3:
            if not parts.has(group):
                parts[group] = []
            parts[group].append([item, item.position])
    assert(parts.size() >= 9)
    root.add_child(game)
    game.set_process(false)
    var player := ProjectSettings.globalize_path("res://../build/cloud/offline-starcatch/player")
    var child := OS.execute_with_pipe(player, ["--pipe"])
    var pipe: FileAccess = child.stdio
    for tick in 650:
        if tick % 10 == 0:
            await process_frame
        var fields := pipe.get_line().split(" ", false)
        assert(fields.size() == 58)
        for group in parts:
            var i: int = (group - 3) * 2
            var expected := Vector2(int(fields[i]), int(fields[i+1]))
            for part in parts[group]:
                assert(part[0].position - part[1] == expected)
        var diff := int(fields[2]) - int(fields[0])
        var key := 2 if diff > 2 else (1 if diff < -2 else 0)
        for code in [KEY_LEFT, KEY_RIGHT]:
            var event := InputEventKey.new()
            event.keycode = code
            event.pressed = key == (1 if code == KEY_LEFT else 2)
            Input.parse_input_event(event)
        Input.flush_buffered_events()
        pipe.store_line(str(key))
        pipe.flush()
        game.call("_process", 1.0 / 30)
    pipe.store_line("-1")
    pipe.flush()
    pipe.close()
    game.free()

func write_source(path: String, code: String):
    var file := FileAccess.open(path, FileAccess.WRITE)
    assert(file)
    file.store_string(code)
    file.close()

func attach(parent, script):
    var node := Node2D.new()
    node.set_script(script)
    parent.add_child(node)
    return node

func test_cache():
    var folder := "user://dumlet-cache/"
    DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(folder))
    var path := folder + "client.dum"
    write_source(folder + "outer.dum", "import inner;\nint step(){return amount();}\n")
    var code := """import outer;
int count = 0;
int[] cells;
string text = "x";
void ready(){cells = new int[2];}
void process(int dt){
    cells[0] = cells[0] + step();
    text = text + "y";
    count = count + 1;
    node_x = cells[0] + count;
}
void exit_tree(){}
"""
    write_source(path, code)
    var script = load(path)
    var parent := Node2D.new()
    root.add_child(parent)
    var first
    var previous := -1
    for n in [2, 2, 5]:
        if previous != n:
            write_source(folder + "inner.dum", "int amount(){return %d;}\n" % n)
        previous = n
        var item = attach(parent, script)
        item.call("_process", 0.01)
        assert(item.position.x == n + 1)
        if not first:
            first = item
    var second = parent.get_child(1)
    second.call("_process", 0.01)
    assert(second.position.x == 6)
    first.call("_process", 0.01)
    assert(first.position.x == 6)
    first.free()
    second.call("_process", 0.01)
    assert(second.position.x == 9)
    write_source(path, code.replace("count = 0", "count = 7"))
    var last = attach(parent, script)
    last.call("_process", 0.01)
    assert(last.position.x == 13)
    parent.free()

func test_recovery():
    var path := "user://recovery.dum"
    var parent := Node2D.new()
    root.add_child(parent)
    var code := "void ready(){}\nvoid process(int t){node_x = node_x + 2;}\nvoid exit_tree(){}"
    write_source(path, code)
    var script = load(path)
    var first = attach(parent, script)
    first.call("_process", 0.01)
    assert(first.position.x == 2)
    write_source(path, "invalid source")
    var broken = attach(parent, script)
    broken.call("_process", 0.01)
    assert(broken.position.x == 0)
    write_source(path, code.replace("+ 2", "+ 7"))
    var fixed = attach(parent, script)
    fixed.call("_process", 0.01)
    first.call("_process", 0.01)
    assert(first.position.x == 4 and fixed.position.x == 7)
    if OS.get_environment("DUMLET_BACKEND") == "embedded":
        for body in ["while (true) {}", "node_x = 1 / node_y;"]:
            write_source(path, code.replace("node_x = node_x + 2;", "pose(3, 42, 0); " + body))
            var node := Node2D.new()
            var part := Node2D.new()
            part.set_meta("motion", 3)
            part.position = Vector2(10, 20)
            node.add_child(part)
            node.set_script(script)
            parent.add_child(node)
            node.call("_process", 0.01)
            assert(node.position == Vector2.ZERO and part.position == Vector2(10, 20))
        write_source(path, code.replace("ready(){}", "ready(){while (true) {}}"))
        var startup = attach(parent, script)
        startup.call("_process", 0.01)
        assert(startup.position == Vector2.ZERO)
        write_source(path, code.replace("exit_tree(){}", "exit_tree(){while (true) {}}"))
        attach(parent, script).free()
        first.call("_process", 0.01)
        assert(first.position.x == 6)
    parent.free()

func test_budget():
    var path := "user://budget.dum"
    write_source(path, "void ready(){} void process(int t){while(true){}} void exit_tree(){}")
    var script = load(path)
    var parent := Node2D.new()
    root.add_child(parent)
    var healthy = attach(parent, load("res://scripts/mover.dum"))
    healthy.set_process(false)
    for i in 3:
        attach(parent, script).call("_process", 0.01)
    healthy.call("_process", 0.01)
    assert(healthy.position.x == 0)
    await process_frame
    await process_frame
    healthy.call("_process", 0.01)
    assert(healthy.position.x == 1)
    parent.free()

func test_lifetime():
    for i in 100:
        var scene = load("res://movers.tscn").instantiate()
        root.add_child(scene)
        var a = scene.get_node("A")
        a.call("_process", 0.01)
        assert(a.position.x == 11)
        scene.remove_child(a)
        a.set_script(null)
        a.set_script(load("res://scripts/vertical.dum"))
        a.request_ready()
        scene.add_child(a)
        a.call("_process", 0.01)
        assert(a.position == Vector2(11,81))
        scene.free()
        if (i + 1) % 10 == 0:
            var stats := FileAccess.open("/proc/self/statm", FileAccess.READ)
            var pages := stats.get_line().split(" ")
            print("RSS_PAGES ", i + 1, " ", pages[1])
