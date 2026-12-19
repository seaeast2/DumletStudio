#pragma once
#include <chrono>
#include <cstdlib>
#include <cstdio>

struct Metrics {
    bool enabled = std::getenv("DUMLET_METRICS") != nullptr;
    long long compiles = 0, exchanges = 0, steps = 0, active = 0, peak = 0;
    long long compile_ns = 0, launch_ns = 0, run_ns = 0, parse_ns = 0, apply_ns = 0;
    using Clock = std::chrono::steady_clock;
    Clock::time_point now() const { return enabled ? Clock::now() : Clock::time_point{}; }
    void sample(Clock::time_point &start, long long &total) {
        if (!enabled) return;
        auto end = now();
        total += std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        start = end;
    }
    void report() const {
        if (enabled)
            std::printf("METRICS %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld\n",
                    compiles, exchanges, steps, active, peak, compile_ns, launch_ns, run_ns, parse_ns, apply_ns);
    }
};
static Metrics metrics;
