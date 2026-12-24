// Linux binary distribution launcher. Run tools without passing project paths
// through a shell. The install tree can be read-only after installation.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;
using std::string;
using Args = std::vector<string>;

static void run(Args args, const fs::path &cwd = {}, const fs::path &capture = {}) {
    std::vector<char *> argv;
    for (auto &arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid = fork();
    if (pid < 0) throw std::runtime_error("fork failed");
    if (pid == 0) {
        if (!cwd.empty() && chdir(cwd.c_str())) { perror("chdir"); _exit(1); }
        if (!capture.empty() && !freopen(capture.c_str(), "w", stdout)) { perror("stdout"); _exit(1); }
        execvp(argv[0], argv.data());
        perror(argv[0]);
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) throw std::runtime_error("waitpid failed");
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status))
        throw std::runtime_error("Command failed: " + args[0]);
}

static void compile(const fs::path &compiler, const fs::path &project, const fs::path &source,
                    const fs::path &out, bool embedded) {
    Args args{"timeout", "10", compiler, "--verify-ir"};
    if (embedded) args.insert(args.end(), {"-d", "--depfile", out.string() + ".deps"});
    else args.insert(args.end(), {"--opt=2", "--regalloc=linear"});
    args.insert(args.end(), {"-I", source.parent_path(), "-o", out,
                project/"bindings/api.dum", source, project/"bindings/main.dum"});
    run(args);
}

struct Staging {
    fs::path dir;
    explicit Staging(const fs::path &parent) {
        string pattern = (parent/".studio-XXXXXX").string();
        if (!mkdtemp(pattern.data())) throw std::runtime_error("Cannot create staging directory");
        dir = pattern;
    }
    ~Staging() { std::error_code ec; fs::remove_all(dir, ec); }
};

static void build(const fs::path &project, const fs::path &tools, const string &preview = {}) {
    // Publish only after all four games compile and their offline player runs.
    fs::create_directories(project/"dist");
    Staging tmp(project/"dist");
    run({tools/"godot", "--headless", "--path", project/"godot", "--script",
         tools/"export.gdc", "--", tmp.dir});
    bool selected = false;
    for (string id : {"dawn", "flight", "moonwake", "starcatch"}) {
        if (!preview.empty() && id != preview) continue;
        selected = true;
        auto dir = tmp.dir/"game"/id;
        fs::create_directories(dir);
        fs::rename(tmp.dir/(id + ".level"), dir/"scene.level");
        auto manifest = project/"samples"/(id + ".nodes");
        if (fs::exists(manifest)) {
            std::ifstream in(manifest);
            string node, src, extra;
            if (!(in >> node >> src) || node != "." || src.find("res://") != 0 || (in >> extra))
                throw std::runtime_error("Expected a single root script in " + manifest.string());
            compile(tools/"dumletc", project, project/"godot"/src.substr(6), dir/"game.vm", false);
        } else {
            run({"timeout", "10", tools/"dumletc", "--verify-ir", "--opt=2", "--regalloc=linear", "-o", dir/"game.vm",
                 project/"samples"/(id + ".dum")});
        }
        if (!preview.empty()) {
            fs::create_symlink(tools/"pc32", dir/"player");
            run({dir/"player"});
            return;
        }
        fs::copy_file(tools/"arm", dir/(id + ".gpe"));
        // The player reads the scene next to argv[0].
        fs::create_symlink(tools/"offline", dir/"player");
        run({"timeout", "10", dir/"player", "29", tmp.dir/"frame.ppm"});
        if (id != "starcatch") {
            auto track = tmp.dir/(id + ".track");
            run({"timeout", "10", dir/"player", id == "flight" ? "360" : "640", "--track"}, {}, track);
        }
        fs::remove(dir/"player");
    }
    if (!selected) throw std::runtime_error("Unknown PC32 scene");
    auto zip = tmp.dir/"cloudpost.zip";
    run({"python3", "-I", "-m", "zipfile", "-c", zip, "game"}, tmp.dir);
    run({"python3", "-I", "-m", "zipfile", "-t", zip}, tmp.dir);
    for (string id : {"dawn", "flight", "moonwake"})
        fs::rename(tmp.dir/(id + ".track"), project/"godot"/(id + ".track"));
    fs::rename(zip, project/"dist/cloudpost.zip");
    std::cout << "Built " << project/"dist/cloudpost.zip" << '\n';
}

static void check(const fs::path &project, const fs::path &tools) {
    // Godot may exit successfully even when an individual script failed.
    // Verify that the expected number of ready/process callbacks ran.
    setenv("DUMLET_METRICS", "1", 1);
    Staging tmp(project/"build");
    for (string scene : {"starcatch", "movers"}) {
        auto log = tmp.dir/"check.log";
        run({tools/"godot", "--headless", "--path", project/"godot", "--fixed-fps", "30",
             "--quit-after", "10", "res://" + scene + ".tscn"}, {}, log);
        std::ifstream input(log);
        bool passed = false;
        string line;
        while (std::getline(input, line)) {
            std::cout << line << '\n';
            if (line.rfind("METRICS ", 0) != 0) continue;
            std::istringstream stats(line.substr(8));
            int compiles, exchanges, steps, active;
            passed = (stats >> compiles >> exchanges >> steps >> active)
                && active == 0 && steps == (scene == "starcatch" ? 10 : 22);
        }
        if (!passed) throw std::runtime_error(scene + " callback check failed");
    }
}

int main(int argc, char **argv) try {
    const auto home = fs::canonical("/proc/self/exe").parent_path().parent_path();
    const auto tools = home/"libexec";
    const string cmd = argc > 1 ? argv[1] : "--help";
    if (cmd == "--version") {
        std::cout << "Dumlet Studio " STUDIO_VERSION "\n";
        return 0;
    }
    if (cmd == "--help" || cmd == "-h") {
        std::cout << "Dumlet Studio " STUDIO_VERSION "\n  dumlet-studio init DIRECTORY\n"
                     "  dumlet-studio editor|play|build|check [DIRECTORY]\n"
                     "  dumlet-studio pc32 SCENE [DIRECTORY]\n"
                     "  dumlet-studio sdk [COMMAND [ARGS...]]\n";
        return 0;
    }
    if (cmd == "sdk") {
        auto sdk = home/"GPH_SDK";
        auto chain = sdk/"tools/gcc-4.2.4-glibc-2.7-eabi";
        if (argc == 2) { std::cout << sdk.string() << '\n'; return 0; }
        setenv("GPH_SDK", sdk.c_str(), 1);
        setenv("SDK_HOME", sdk.c_str(), 1);
        setenv("TOOLCHAIN", chain.c_str(), 1);
        setenv("SYSROOT", (chain/"arm-gph-linux-gnueabi/sys-root").c_str(), 1);
        setenv("CROSS_COMPILE", "arm-gph-linux-gnueabi-", 1);
        setenv("CC", "arm-gph-linux-gnueabi-gcc", 1);
        setenv("CXX", "arm-gph-linux-gnueabi-g++", 1);
        string path = (chain/"bin").string() + ":" + (getenv("PATH") ? getenv("PATH") : "/usr/bin:/bin");
        setenv("PATH", path.c_str(), 1);
        execvp(argv[2], argv + 2);
        perror(argv[2]);
        return 127;
    }
    if (cmd == "--compile-node" && (argc == 4 || argc == 5) && getenv("DUMLET_STUDIO_PROJECT")) {
        compile(tools/"dumletc", getenv("DUMLET_STUDIO_PROJECT"), argv[2], argv[3], argc == 5);
        return 0;
    }
    const int path_index = cmd == "pc32" ? 3 : 2;
    if (argc < path_index || argc > path_index + 1 || (cmd == "init" && argc != 3))
        throw std::runtime_error("See --help");
    auto project = fs::absolute(argc > path_index ? argv[path_index] : ".");
    if (!project.has_filename()) project = project.parent_path();
    if (cmd == "init") {
        if (fs::exists(project)) throw std::runtime_error("Choose a new project directory");
        fs::create_directories(project.parent_path());
        Staging tmp(project.parent_path());
        run({"tar", "-xzf", home/"share/cloudpost.tar.gz", "-C", tmp.dir});
        fs::rename(tmp.dir, project);
        std::cout << "Created " << project << '\n';
        return 0;
    }
    project = fs::canonical(project);
    // Studio 3D projects keep the Godot scene tree and add-ons at the root.
    // Their game VM is built by the project's own Studio 3D targets.
    if (fs::is_regular_file(project/"project.godot") && fs::is_regular_file(project/"project.json")) {
        if (cmd != "editor")
            throw std::runtime_error("Studio 3D project: use make run, make levels-check or make package in the project directory");
        run({tools/"godot", "--path", project, "--editor"});
        return 0;
    }
    if (!fs::is_regular_file(project/"godot/project.godot") || !fs::is_regular_file(project/"bindings/api.dum"))
        throw std::runtime_error("Expected a Studio project directory. Use init only to create a new project.");
    auto godot = project/"godot";
    setenv("DUMLET_STUDIO_HOME", home.c_str(), 1);
    setenv("DUMLET_STUDIO_PROJECT", project.c_str(), 1);
    fs::create_directories(project/"build/cloud");
    // Pre-register the extension so a new project can run before opening the editor.
    if (!fs::exists(godot/".godot/extension_list.cfg")) {
        fs::create_directories(godot/".godot");
        std::ofstream list(godot/".godot/extension_list.cfg");
        list << "res://addons/dumlet/dumlet.gdextension\n";
        if (!list) throw std::runtime_error("Cannot register Dumlet extension");
    }
    if (cmd == "build") build(project, tools);
    else if (cmd == "editor") run({tools/"godot", "--path", godot, "--editor"});
    else if (cmd == "play") run({tools/"godot", "--path", godot, "res://starcatch.tscn"});
    else if (cmd == "check") check(project, tools);
    else if (cmd == "pc32" && *argv[2]) build(project, tools, argv[2]);
    else throw std::runtime_error("Unknown command. See --help");
    return 0;
} catch (const std::exception &e) {
    std::cerr << "Dumlet Studio: " << e.what() << '\n';
    return 1;
}
