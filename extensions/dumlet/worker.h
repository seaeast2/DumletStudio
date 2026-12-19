#pragma once
#include "metrics.h"
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sstream>
#include <vector>

namespace dumlet {
using namespace godot;

// Reference backend. The child opens its VM file after the first request.
struct Worker {
    int fd = -1;
    pid_t pid = -1;
    std::string pending_file;

    bool running() const { return fd >= 0; }
    void cleanup() {
        if (pending_file.empty()) return;
        unlink(pending_file.c_str());
        pending_file.clear();
    }

    void stop() {
        cleanup();
        if (fd < 0) return;
        send(fd, "-1 0 0 0\n", 9, MSG_NOSIGNAL);
        pollfd end{fd, POLLIN, 0};
        if (poll(&end, 1, 250) <= 0 || !(end.revents & POLLHUP)) {
            kill(pid, SIGKILL);
        }
        close(fd);
        fd = -1;
        int status;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    }

    bool start(const Tools &tools, const String &source, const String &target) {
        auto path = target.utf8();
        unlink(path.get_data());
        Array output;
        auto begin = metrics.now();
        ++metrics.compiles;
        int result = tools.compile(source, target, output, false);
        metrics.sample(begin, metrics.compile_ns);
        if (result != 0 || !FileAccess::file_exists(target)) {
            UtilityFunctions::push_error(source, ": ", output);
            unlink(path.get_data());
            return false;
        }

        int pair[2];
        if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, pair)) {
            unlink(path.get_data());
            UtilityFunctions::push_error("Cannot create Dumlet socket");
            return false;
        }
        auto player = tools.player.utf8();
        char option[] = "--node";
        char *args[] = {player.ptrw(), option, path.ptrw(), nullptr};
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, pair[1], STDIN_FILENO);
        result = posix_spawn(&pid, args[0], &actions, nullptr, args, environ);
        posix_spawn_file_actions_destroy(&actions);
        close(pair[1]);
        if (!result) fd = pair[0];
        else close(pair[0]);
        metrics.sample(begin, metrics.launch_ns);
        if (result) {
            unlink(path.get_data());
            UtilityFunctions::push_error(source, " Dumlet startup failed");
            return false;
        }
        pending_file = path.get_data();
        return true;
    }

    bool exchange(Vector2 pos, int key, int micros, int (&offsets)[60]) {
        auto begin = metrics.now();
        ++metrics.exchanges;
        char request[128], reply[1024];
        int size = snprintf(request, sizeof request, "%d %d %d %d\n", key, int(pos.x), int(pos.y), micros);
        if (send(fd, request, size, MSG_NOSIGNAL) != size) return false;
        pollfd input{fd, POLLIN, 0};
        if (poll(&input, 1, 500) <= 0) return false;
        int n = recv(fd, reply, sizeof reply, 0);
        if (n <= 0) return false;
        // The child loads its VM only after receiving the first packet.
        metrics.sample(begin, pending_file.empty() ? metrics.run_ns : metrics.launch_ns);
        cleanup();
        std::istringstream stream(std::string(reply, n));
        for (int &v : offsets) if (!(stream >> v)) return false;
        metrics.sample(begin, metrics.parse_ns);
        return true;
    }
};
}
