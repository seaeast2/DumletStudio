#pragma once

namespace dumlet {
using namespace godot;

// The source checkout uses its build scripts. A packaged project receives
// the installation location from the launcher, including F6 child processes.
struct Tools {
    String launcher, compiler, player;
    bool installed;

    explicit Tools(const String &project) {
        String home = OS::get_singleton()->get_environment("DUMLET_STUDIO_HOME");
        installed = !home.is_empty();
        launcher = installed ? home.path_join("bin/dumlet-studio") : project.path_join("scripts/compile-node.sh");
        compiler = installed ? home.path_join("libexec/dumletc") : project.path_join("vendor/dumlet/out/dumletc");
        player = installed ? home.path_join("libexec/offline") : project.path_join("build/cloud/offline");
    }

    int compile(const String &source, const String &target, Array &output, bool embedded) const {
        PackedStringArray args;
        if (installed) args.push_back("--compile-node");
        args.push_back(source);
        args.push_back(target);
        if (embedded) args.push_back("embedded");
        return OS::get_singleton()->execute(launcher, args, output, true);
    }
};
}
