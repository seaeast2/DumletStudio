@tool
extends EditorPlugin

func _enter_tree():
    start.call_deferred()

func start():
    await get_tree().create_timer(2).timeout
    EditorInterface.open_scene_from_path("res://movers.tscn")
    await get_tree().create_timer(1).timeout
    var dialog := get_script_create_dialog()
    dialog.config("Node2D", "res://scripts/editor_test", false)
    dialog.popup_centered()
    var found := false
    for choice in dialog.find_children("*", "OptionButton", true, false):
        for index in choice.item_count:
            if choice.get_item_text(index) == "Dumlet":
                choice.select(index)
                choice.item_selected.emit(index)
                found = true
                break
    assert(found)
    await get_tree().process_frame
    dialog.script_created.connect(created, CONNECT_ONE_SHOT)
    dialog.get_ok_button().pressed.emit()

func created(script: Script):
    assert(script.resource_path == "res://scripts/editor_test.dum")
    assert("void process" in script.source_code)
    var node := EditorInterface.get_edited_scene_root().get_node("A")
    node.set_script(script)
    await get_tree().process_frame
    EditorInterface.edit_script(script)
    await get_tree().create_timer(1).timeout
    var editor = EditorInterface.get_script_editor().get_current_editor().get_base_editor()
    editor.select_all()
    editor.insert_text_at_caret(editor.text.replace("+ 1", "+ 3") + "\n// 이동\n")
    await get_tree().create_timer(1).timeout
    assert(EditorInterface.save_scene() == OK)
    await get_tree().process_frame
    EditorInterface.play_current_scene()
    await get_tree().create_timer(4).timeout
    assert(EditorInterface.is_playing_scene())
    EditorInterface.stop_playing_scene()
    await get_tree().create_timer(1).timeout
    while EditorInterface.get_resource_filesystem().is_scanning():
        await get_tree().process_frame
    print("Dumlet editor OK")
    get_tree().quit()
