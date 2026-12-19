#pragma once

#include "dvm_embed.h"
#include "metrics.h"
#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

namespace dumlet {
using namespace godot;

inline bool use_worker() {
    static const bool worker = [] {
        const char *value = std::getenv("DUMLET_BACKEND");
        if (!value || !*value || std::string(value) == "embedded") return false;
        if (std::string(value) != "worker")
            UtilityFunctions::push_warning("Unknown DUMLET_BACKEND. Using worker for isolation.");
        return true;
    }();
    return worker;
}

// One -I directory per absolute script path, one ABI per loaded extension.
// Compare source bytes even on filesystems with coarse timestamps. For the
// compiler executable, use Linux inode and change time to avoid reading the
// entire executable again on every node attachment.
struct Dependency {
    std::string path;
    std::string contents;
    struct stat info{};
    bool executable = false;

    bool snapshot(const timespec &compile_start) {
        // Never associate old bytecode with a source saved during compilation.
        if (stat(path.c_str(), &info) ||
            info.st_ctim.tv_sec > compile_start.tv_sec ||
            (info.st_ctim.tv_sec == compile_start.tv_sec &&
             info.st_ctim.tv_nsec >= compile_start.tv_nsec)) return false;
        if (executable) return true;
        std::ifstream file(path, std::ios::binary);
        if (!file) return false;
        contents.assign(std::istreambuf_iterator<char>(file), {});
        return !file.bad() && same_file();
    }

    bool same_file() const {
        struct stat now{};
        return stat(path.c_str(), &now) == 0 && info.st_dev == now.st_dev &&
            info.st_ino == now.st_ino && info.st_size == now.st_size &&
            info.st_ctim.tv_sec == now.st_ctim.tv_sec &&
            info.st_ctim.tv_nsec == now.st_ctim.tv_nsec;
    }

    bool unchanged() const {
        if (executable) return same_file();
        std::ifstream file(path, std::ios::binary);
        return file && std::equal(contents.begin(), contents.end(),
                std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()) && !file.bad();
    }
};

struct Program {
    std::unique_ptr<dvm_program, decltype(&dvm_program_release)> code{nullptr, dvm_program_release};
    std::vector<Dependency> dependencies;

    bool valid() const {
        if (!code || dependencies.empty()) return false;
        for (const auto &dep : dependencies) if (!dep.unchanged()) return false;
        return true;
    }

    void record(const Tools &tools, const std::string &manifest, const timespec &compile_start) {
        std::ifstream file(manifest, std::ios::binary);
        std::string path;
        while (std::getline(file, path, '\0')) {
            if (file.eof() || path.empty()) { dependencies.clear(); return; }
            dependencies.push_back({path});
        }
        if (!file.eof() || dependencies.size() < 3) { dependencies.clear(); return; }
        dependencies.push_back({tools.launcher.utf8().get_data()});
        dependencies.back().executable = tools.installed;
        dependencies.push_back({tools.compiler.utf8().get_data()});
        dependencies.back().executable = true;
        for (auto &dep : dependencies) {
            if (!dep.snapshot(compile_start)) { dependencies.clear(); return; }
        }
    }
};

struct Scene {
    std::map<std::string, Program> programs;
    uint64_t frame = 0;
    // Keep scene dispatch deterministic across machines and scheduler stalls.
    // Bound each resume separately, including CPU time spent in library calls.
    static constexpr unsigned tick_limit = 200000;
    unsigned spent = 0;
    bool warned = false;
    unsigned users = 0;

    bool can_update() {
        const auto current = Engine::get_singleton()->get_process_frames();
        if (current != frame) {
            frame = current;
            spent = 0;
        }
        if (spent < 3 * tick_limit) return true;
        if (!warned) {
            UtilityFunctions::push_warning("Dumlet scene instruction budget exhausted. Skipping remaining ticks.");
            warned = true;
        }
        return false;
    }

    dvm_program *load(const Tools &tools, const String &source, const String &target) {
        auto &slot = programs[source.utf8().get_data()];
        if (slot.valid()) return slot.code.get();
        slot = Program{};
        std::string path = target.utf8().get_data();
        std::string manifest = path + ".deps";
        std::string debug = path.substr(0, path.size() - 3) + ".obj.json";
        unlink(path.c_str());
        unlink(manifest.c_str());
        Array output;
        auto begin = metrics.now();
        timespec compile_start{};
        clock_gettime(CLOCK_REALTIME, &compile_start);
        ++metrics.compiles;
        int result = tools.compile(source, target, output, true);
        metrics.sample(begin, metrics.compile_ns);
        if (!result && FileAccess::file_exists(target)) {
            const dvm_binding bindings[] = {{"frame",55}, {"pose",56}, {"node_value",57}};
            auto bytes = FileAccess::get_file_as_bytes(target);
            slot.code.reset(dvm_program_load(reinterpret_cast<const char *>(bytes.ptr()), bytes.size(), bindings, 3));
            if (slot.code) slot.record(tools, manifest, compile_start);
            else UtilityFunctions::push_error(source, ": ", dvm_last_error());
        } else {
            UtilityFunctions::push_error(source, ": ", output);
        }
        unlink(path.c_str());
        unlink(manifest.c_str());
        unlink(debug.c_str());
        metrics.sample(begin, metrics.launch_ns);
        return slot.code.get();
    }
};

// Key by the top-level scene under the viewport, including test scenes and
// overlapping transitions. Only the main thread enters the interpreter.
static std::map<uint64_t, Scene> scenes;

struct Embedded {
    Scene *scene = nullptr;
    uint64_t owner = 0;
    dvm_instance *state = nullptr;
    int input[3]{};
    int offsets[60]{};
    uint32_t changed = 0;
    bool failed = false;

    static dvm_action host(void *user, int slot, int a, int b, int c, int *result) {
        auto &self = *static_cast<Embedded *>(user);
        switch (slot) {
            case 55:
                self.offsets[0] = a;
                self.offsets[1] = b;
                return DVM_SUSPEND;
            case 56:
                if (a >= 3 && a < 32) {
                    int index = (a - 2) * 2;
                    if (self.offsets[index] != b || self.offsets[index + 1] != c) {
                        self.changed |= 1u << a;
                        self.offsets[index] = b;
                        self.offsets[index + 1] = c;
                    }
                }
                return DVM_CONTINUE;
            case 57:
                if (unsigned(a) >= 3) return DVM_REJECT;
                *result = self.input[a];
                return DVM_CONTINUE;
            default: return DVM_REJECT;
        }
    }

    bool start(Node *node, const Tools &tools, const String &source, const String &target) {
        Node *top = node;
        while (top->get_parent() && top->get_parent()->get_parent()) top = top->get_parent();
        owner = top->get_instance_id();
        scene = &scenes[owner];
        ++scene->users;
        auto program = scene->load(tools, source, target);
        if (!program) return false;
        auto begin = metrics.now();
        state = dvm_instance_create(program, host, this);
        metrics.sample(begin, metrics.launch_ns);
        if (!state) {
            UtilityFunctions::push_error(source, ": ", dvm_last_error());
            return false;
        }
        ++metrics.active;
        return true;
    }

    bool resume(Vector2 position, int key, int micros, bool ready, const String &source) {
        input[0] = int(position.x);
        input[1] = int(position.y);
        input[2] = micros;
        changed = 0;
        auto begin = metrics.now();
        auto status = dvm_resume(state, key, ready ? 500000 : Scene::tick_limit, ready ? 10000 : 4000);
        if (!ready) scene->spent += status == DVM_LIMIT ? Scene::tick_limit : dvm_steps(state);
        if (metrics.enabled) {
            metrics.sample(begin, ready ? metrics.launch_ns : metrics.run_ns);
            metrics.peak = std::max(metrics.peak, (long long)dvm_steps(state));
        }
        failed = status != DVM_FRAME;
        if (!failed && *dvm_output(state)) std::fputs(dvm_output(state), stdout);
        if (failed) UtilityFunctions::push_error(source, " Dumlet ",
                status == DVM_DONE ? "unexpected return" : dvm_last_error());
        return !failed;
    }

    void stop(const String &source) {
        if (state) {
            if (!failed) {
                if (dvm_resume(state, -1, 100000, 4000) != DVM_DONE)
                    UtilityFunctions::push_error(source, " Dumlet exit: ", dvm_last_error());
                else if (*dvm_output(state)) std::fputs(dvm_output(state), stdout);
            }
            dvm_instance_destroy(state);
            --metrics.active;
        }
        if (scene && !--scene->users) scenes.erase(owner);
        *this = Embedded{};
    }
};
}
