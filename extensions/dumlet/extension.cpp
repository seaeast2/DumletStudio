#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/classes/script_extension.hpp>
#include <godot_cpp/classes/script_language_extension.hpp>
#include <godot_cpp/classes/resource_format_loader.hpp>
#include <godot_cpp/classes/resource_format_saver.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/input_event.hpp>
using namespace godot;

static ScriptLanguage *language;
static bool callback(const StringName &name) {
    return String(name) == "_ready" || String(name) == "_process" || String(name) == "_exit_tree";
}

class DumletScript : public ScriptExtension {
    GDCLASS(DumletScript, ScriptExtension)
    static void _bind_methods() {}
public:
    String source;
    bool scene_class() const { return source.begins_with("// @node3d "); }
    bool _editor_can_reload_from_file() override { return true; }
    void _placeholder_erased(void *p_placeholder) override {}
    bool _can_instantiate() const override { return !Engine::get_singleton()->is_editor_hint(); }
    Ref<Script> _get_base_script() const override { return {}; }
    StringName _get_global_name() const override { return {}; }
    bool _inherits_script(const Ref<Script> &p_script) const override { return {}; }
    StringName _get_instance_base_type() const override { return scene_class() ? "Node3D" : "Node2D"; }
    void *_instance_create(Object *p_for_object) const override;
    void *_placeholder_instance_create(Object *p_for_object) const override { return internal::gdextension_interface_placeholder_script_instance_create(language->_owner, _owner, p_for_object->_owner); }
    bool _instance_has(Object *p_object) const override { return p_object && p_object->get_script() == Variant(this); }
    bool _has_source_code() const override { return true; }
    String _get_source_code() const override { return source; }
    void _set_source_code(const String &p_code) override { source = p_code; }
    Error _reload(bool p_keep_state) override {
        auto file = FileAccess::open(get_path(), FileAccess::READ);
        if (file.is_null()) return ERR_FILE_CANT_OPEN;
        source = file->get_as_text();
        return OK;
    }
    StringName _get_doc_class_name() const override { return {}; }
    TypedArray<Dictionary> _get_documentation() const override { return {}; }
    String _get_class_icon_path() const override { return {}; }
    bool _has_method(const StringName &p_method) const override { return !scene_class() && callback(p_method); }
    bool _has_static_method(const StringName &p_method) const override { return {}; }
    Variant _get_script_method_argument_count(const StringName &p_method) const override { return {}; }
    Dictionary _get_method_info(const StringName &p_method) const override { return {}; }
    bool _is_tool() const override { return {}; }
    bool _is_valid() const override { return true; }
    bool _is_abstract() const override { return {}; }
    ScriptLanguage *_get_language() const override { return language; }
    bool _has_script_signal(const StringName &p_signal) const override { return {}; }
    TypedArray<Dictionary> _get_script_signal_list() const override { return {}; }
    bool _has_property_default_value(const StringName &p_property) const override { return {}; }
    Variant _get_property_default_value(const StringName &p_property) const override { return {}; }
    void _update_exports() override {}
    TypedArray<Dictionary> _get_script_method_list() const override { return {}; }
    TypedArray<Dictionary> _get_script_property_list() const override { return {}; }
    int32_t _get_member_line(const StringName &p_member) const override { return -1; }
    Dictionary _get_constants() const override { return {}; }
    TypedArray<StringName> _get_members() const override { return {}; }
    bool _is_placeholder_fallback_enabled() const override { return {}; }
    Variant _get_rpc_config() const override { return {}; }
};

class DumletLanguage : public ScriptLanguageExtension {
    GDCLASS(DumletLanguage, ScriptLanguageExtension)
    static void _bind_methods() {}
public:
    String _get_name() const override { return "Dumlet"; }
    void _init() override {}
    String _get_type() const override { return "DumletScript"; }
    String _get_extension() const override { return "dum"; }
    void _finish() override {}
    PackedStringArray _get_reserved_words() const override { return {}; }
    bool _is_control_flow_keyword(const String &p_keyword) const override { return {}; }
    PackedStringArray _get_comment_delimiters() const override { return PackedStringArray({"//", "/* */"}); }
    PackedStringArray _get_doc_comment_delimiters() const override { return {}; }
    PackedStringArray _get_string_delimiters() const override { return PackedStringArray({"\" \""}); }
    Ref<Script> _make_template(const String &p_template, const String &p_class_name, const String &p_base_class_name) const override {
        if (ClassDB::is_parent_class(p_base_class_name, "Node3D")) {
            Ref<DumletScript> script;
            script.instantiate();
            script->source = "// @node3d Actor\nclass Actor {\n    int hp; // @field int 3\n    void ready() {}\n    void fixed() {}\n    void contact(int event) {}\n    void exit_tree() {}\n};\n";
            return script;
        }
        if (!ClassDB::is_parent_class(p_base_class_name, "Node2D")) {
            UtilityFunctions::push_error("Dumlet requires Node2D or Node3D");
            return {};
        }
        Ref<DumletScript> script;
        script.instantiate();
        script->source = "void ready() {}\n\nvoid process(int delta_us) {\n    node_x = node_x + 1;\n}\n\nvoid exit_tree() {}\n";
        return script;
    }
    TypedArray<Dictionary> _get_built_in_templates(const StringName &p_object) const override { return {}; }
    bool _is_using_templates() override { return {}; }
    Dictionary _validate(const String &p_script, const String &p_path, bool p_validate_functions, bool p_validate_errors, bool p_validate_warnings, bool p_validate_safe_lines) const override {
        Dictionary result;
        result["valid"] = true;
        result["functions"] = Array();
        result["errors"] = Array();
        result["warnings"] = Array();
        result["safe_lines"] = Array();
        return result;
    }
    String _validate_path(const String &p_path) const override { return {}; }
    Object *_create_script() const override { return memnew(DumletScript); }
    bool _has_named_classes() const override { return {}; }
    bool _supports_builtin_mode() const override { return {}; }
    bool _supports_documentation() const override { return {}; }
    bool _can_inherit_from_file() const override { return {}; }
    int32_t _find_function(const String &p_function, const String &p_code) const override { return -1; }
    String _make_function(const String &p_class_name, const String &p_function_name, const PackedStringArray &p_function_args) const override { return {}; }
    bool _can_make_function() const override { return {}; }
    Error _open_in_external_editor(const Ref<Script> &p_script, int32_t p_line, int32_t p_column) override { return ERR_UNAVAILABLE; }
    bool _overrides_external_editor() override { return {}; }
    ScriptLanguage::ScriptNameCasing _preferred_file_name_casing() const override { return {}; }
    Dictionary _complete_code(const String &p_code, const String &p_path, Object *p_owner) const override { return {}; }
    Dictionary _lookup_code(const String &p_code, const String &p_symbol, const String &p_path, Object *p_owner) const override { return {}; }
    String _auto_indent_code(const String &p_code, int32_t p_from_line, int32_t p_to_line) const override { return p_code; }
    void _add_global_constant(const StringName &p_name, const Variant &p_value) override {}
    void _add_named_global_constant(const StringName &p_name, const Variant &p_value) override {}
    void _remove_named_global_constant(const StringName &p_name) override {}
    void _thread_enter() override {}
    void _thread_exit() override {}
    String _debug_get_error() const override { return {}; }
    int32_t _debug_get_stack_level_count() const override { return {}; }
    int32_t _debug_get_stack_level_line(int32_t p_level) const override { return {}; }
    String _debug_get_stack_level_function(int32_t p_level) const override { return {}; }
    String _debug_get_stack_level_source(int32_t p_level) const override { return {}; }
    Dictionary _debug_get_stack_level_locals(int32_t p_level, int32_t p_max_subitems, int32_t p_max_depth) override { return {}; }
    Dictionary _debug_get_stack_level_members(int32_t p_level, int32_t p_max_subitems, int32_t p_max_depth) override { return {}; }
    void *_debug_get_stack_level_instance(int32_t p_level) override { return {}; }
    Dictionary _debug_get_globals(int32_t p_max_subitems, int32_t p_max_depth) override { return {}; }
    String _debug_parse_stack_level_expression(int32_t p_level, const String &p_expression, int32_t p_max_subitems, int32_t p_max_depth) override { return {}; }
    TypedArray<Dictionary> _debug_get_current_stack_info() override { return {}; }
    void _reload_all_scripts() override {}
    void _reload_scripts(const Array &p_scripts, bool p_soft_reload) override {}
    void _reload_tool_script(const Ref<Script> &p_script, bool p_soft_reload) override {}
    PackedStringArray _get_recognized_extensions() const override { return PackedStringArray({"dum"}); }
    TypedArray<Dictionary> _get_public_functions() const override { return {}; }
    Dictionary _get_public_constants() const override { return {}; }
    TypedArray<Dictionary> _get_public_annotations() const override { return {}; }
    void _profiling_start() override {}
    void _profiling_stop() override {}
    void _profiling_set_save_native_calls(bool p_enable) override {}
    void _frame() override {}
    bool _handles_global_class_type(const String &p_type) const override { return {}; }
    Dictionary _get_global_class_name(const String &p_path) const override { return {}; }
};


class DumletLoader : public ResourceFormatLoader {
    GDCLASS(DumletLoader, ResourceFormatLoader)
    static void _bind_methods() {}
public:
    PackedStringArray _get_recognized_extensions() const override { return PackedStringArray({"dum"}); }
    bool _handles_type(const StringName &type) const override {
        return String(type) == "DumletScript" || String(type) == "Script";
    }
    String _get_resource_type(const String &path) const override {
        return path.get_extension() == "dum" ? "DumletScript" : "";
    }
    Variant _load(const String &path, const String &, bool, int32_t) const override {
        auto file = FileAccess::open(path, FileAccess::READ);
        if (file.is_null()) return ERR_FILE_CANT_OPEN;
        Ref<DumletScript> script;
        script.instantiate();
        script->source = file->get_as_text();
        return script;
    }
};

class DumletSaver : public ResourceFormatSaver {
    GDCLASS(DumletSaver, ResourceFormatSaver)
    static void _bind_methods() {}
public:
    bool _recognize(const Ref<Resource> &r) const override { return Ref<DumletScript>(r).is_valid(); }
    PackedStringArray _get_recognized_extensions(const Ref<Resource> &) const override {
        return PackedStringArray({"dum"});
    }
    Error _save(const Ref<Resource> &r, const String &path, uint32_t) override {
        auto file = FileAccess::open(path, FileAccess::WRITE);
        if (file.is_null()) return ERR_FILE_CANT_OPEN;
        file->store_string(Ref<DumletScript>(r)->source);
        file->flush();
        return file->get_error();
    }
};

#include "tools.h"
#include "worker.h"
#include "embedded.h"
#include <thread>

static std::thread::id main_thread;

struct Instance {
    Node2D *node;
    Ref<DumletScript> script;
    struct Part { uint64_t id; int group; Vector2 origin; };
    std::vector<Part> parts;
    dumlet::Embedded embedded;
    dumlet::Worker worker;
    double elapsed = 0;

    void stop() {
        if (embedded.scene) embedded.stop(script->get_path());
        worker.stop();
    }
    ~Instance() { stop(); }

    bool start() {
        stop();
        elapsed = 0;
        parts.clear();
        for (int i = 0; i < node->get_child_count(); ++i) {
            auto part = Object::cast_to<Node2D>(node->get_child(i));
            if (!part || !part->has_meta("motion")) continue;
            int group = part->get_meta("motion");
            if (group >= 3 && group < 32)
                parts.push_back({part->get_instance_id(), group, part->get_position()});
        }
        auto settings = ProjectSettings::get_singleton();
        String root = settings->globalize_path("res://../").simplify_path();
        String source = settings->globalize_path(script->get_path());
        String target = root.path_join("build/cloud/node-" + String::num_int64(getpid()) +
                                      "-" + String::num_uint64(node->get_instance_id()) + ".vm");
        dumlet::Tools tools(root);
        if (!dumlet::use_worker()) {
            if (!embedded.start(node, tools, source, target)) return false;
            return tick(0, 0, true);
        }
        return worker.start(tools, source, target) && tick(0, 0, true);
    }

    bool tick(int key, int micros, bool ready = false) {
        int packet[60];
        const int *offsets = packet;
        uint32_t changed = ~0u;
        if (embedded.state) {
            if (!embedded.resume(node->get_position(), key, micros, ready, script->get_path())) return false;
            offsets = embedded.offsets;
            changed = embedded.changed;
        } else if (!worker.exchange(node->get_position(), key, micros, packet)) {
            UtilityFunctions::push_error(script->get_path(), " Dumlet worker failed or timed out");
            return false;
        }
        auto begin = metrics.now();
        node->set_position(Vector2(offsets[0], offsets[1]));
        for (auto &part : parts) {
            if (!(changed & (1u << part.group))) continue;
            auto item = Object::cast_to<Node2D>(ObjectDB::get_instance(part.id));
            int index = (part.group - 2) * 2;
            if (item && item->get_parent() == node)
                item->set_position(part.origin + Vector2(offsets[index], offsets[index + 1]));
        }
        metrics.sample(begin, metrics.apply_ns);
        ++metrics.steps;
        return true;
    }

    void call(const String &name, double delta) {
        if (std::this_thread::get_id() != main_thread) {
            UtilityFunctions::push_error("Dumlet node callbacks require the main thread");
            return;
        }
        if (name == "_exit_tree") { stop(); return; }
        if (name == "_ready") {
            if (!start()) stop();
            return;
        }
        if (!worker.running() && !embedded.state) return;
        auto input = Input::get_singleton();
        int key = input->is_key_pressed(KEY_LEFT) ? 1 : input->is_key_pressed(KEY_RIGHT) ? 2 : 0;
        int steps = 1;
        if (node->has_meta("starcatch_controls")) {
            if (input->is_action_just_pressed("ui_cancel")) { node->get_tree()->quit(); return; }
            if (input->is_action_just_pressed("ui_focus_next")) {
                node->get_tree()->call_deferred("change_scene_to_file", "res://dawn.tscn");
                return;
            }
            // Catch up on slow frames, but bound work after a long pause.
            elapsed += delta;
            delta = 1.0 / 30;
            steps = int((elapsed + 1e-8) / delta);
            elapsed -= steps * delta;
            if (steps > 5) steps = 5;
        }
        for (int i = 0; i < steps; ++i) {
            if (embedded.scene && !embedded.scene->can_update()) break;
            if (!tick(key, int(delta * 1000000))) {
                stop();
                break;
            }
        }
    }
};

static GDExtensionScriptInstanceInfo3 instance_api() {
    GDExtensionScriptInstanceInfo3 api{};
    api.set_func = [](void *, const void *, const void *) -> GDExtensionBool { return false; };
    api.get_func = [](void *, const void *, void *) -> GDExtensionBool { return false; };
    api.get_property_list_func = [](void *, uint32_t *n) -> const GDExtensionPropertyInfo * { *n=0; return nullptr; };
    api.free_property_list_func = [](void *, const GDExtensionPropertyInfo *, uint32_t) {};
    api.get_method_list_func = [](void *, uint32_t *n) -> const GDExtensionMethodInfo * { *n=0; return nullptr; };
    api.free_method_list_func = [](void *, const GDExtensionMethodInfo *, uint32_t) {};
    api.get_property_type_func = [](void *, const void *, GDExtensionBool *valid) {
        if (valid) *valid = false;
        return GDEXTENSION_VARIANT_TYPE_NIL;
    };
    api.property_can_revert_func = [](void *, const void *) -> GDExtensionBool { return false; };
    api.property_get_revert_func = api.get_func;
    api.get_property_state_func = [](void *, GDExtensionScriptInstancePropertyStateAdd, void *) {};
    api.get_owner_func = [](void *p) -> void * { return static_cast<Instance *>(p)->node->_owner; };
    api.get_script_func = [](void *p) -> void * { return static_cast<Instance *>(p)->script->_owner; };
    api.get_language_func = [](void *) -> void * { return language->_owner; };
    api.is_placeholder_func = [](void *) -> GDExtensionBool { return false; };
    api.has_method_func = [](void *, const void *name) -> GDExtensionBool {
        return callback(*static_cast<const StringName *>(name));
    };
    api.call_func = [](void *p, const void *method, const void *const *args, GDExtensionInt n,
                       void *, GDExtensionCallError *error) {
        const auto &name = *static_cast<const StringName *>(method);
        error->error = GDEXTENSION_CALL_ERROR_INVALID_METHOD;
        if (!callback(name) || n != (String(name) == "_process")) return;
        error->error = GDEXTENSION_CALL_OK;
        static_cast<Instance *>(p)->call(name, n ? double(*static_cast<const Variant *>(args[0])) : 0);
    };
    api.notification_func = [](void *, int32_t, GDExtensionBool) {};
    api.to_string_func = [](void *, GDExtensionBool *valid, void *) { *valid = false; };
    api.free_func = [](void *p) { delete static_cast<Instance *>(p); };
    return api;
}

void *DumletScript::_instance_create(Object *owner) const {
    // SceneTree also instantiates scenes during offline export. Only the
    // native level host dispatches gameplay events for annotated 3D classes.
    if (scene_class()) return _placeholder_instance_create(owner);
    auto node = Object::cast_to<Node2D>(owner);
    if (!node) {
        UtilityFunctions::push_error("Dumlet requires Node2D");
        return nullptr;
    }
    if (Engine::get_singleton()->is_editor_hint()) return _placeholder_instance_create(owner);
    static auto api = instance_api();
    return internal::gdextension_interface_script_instance_create3(&api,
            new Instance{node, Ref<DumletScript>(const_cast<DumletScript *>(this))});
}

static Ref<DumletLoader> loader;
static Ref<DumletSaver> saver;
static void initialize(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
    main_thread = std::this_thread::get_id();
    GDREGISTER_CLASS(DumletLanguage);
    GDREGISTER_CLASS(DumletScript);
    GDREGISTER_CLASS(DumletLoader);
    GDREGISTER_CLASS(DumletSaver);
    language = memnew(DumletLanguage);
    Engine::get_singleton()->register_script_language(language);
    loader.instantiate();
    saver.instantiate();
    ResourceLoader::get_singleton()->add_resource_format_loader(loader, true);
    ResourceSaver::get_singleton()->add_resource_format_saver(saver, true);
}

static void terminate(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
    if (!dumlet::scenes.empty()) UtilityFunctions::push_error("Dumlet scene references leaked");
    metrics.report();
    ResourceSaver::get_singleton()->remove_resource_format_saver(saver);
    ResourceLoader::get_singleton()->remove_resource_format_loader(loader);
    saver.unref();
    loader.unref();
    Engine::get_singleton()->unregister_script_language(language);
    memdelete(language);
}

extern "C" GDExtensionBool GDE_EXPORT dumlet_init(GDExtensionInterfaceGetProcAddress address,
        GDExtensionClassLibraryPtr library, GDExtensionInitialization *initialization) {
    GDExtensionBinding::InitObject init(address, library, initialization);
    init.register_initializer(initialize);
    init.register_terminator(terminate);
    init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
