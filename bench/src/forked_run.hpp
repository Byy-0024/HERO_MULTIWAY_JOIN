#pragma once
// Runs one method of compare_tc and compare_mc in a process of its own (fork), pass by pass,
// under a time limit. The child has the indices of the parent through copy-on-write, so
// nothing is built twice and a method that runs out of time or memory cannot spoil the
// others; after every pass it reports the count and the seconds through a pipe.
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

struct PassResult {
    double seconds = 0;
    long long count = -1;
};

struct ForkedRun {
    std::vector<PassResult> passes;
    bool timed_out = false;  // a pass exceeded the limit: the child was killed
    bool failed = false;     // the child died, or did not report, before the passes were done
};

// `task` computes the task once and returns its count. `before_first` runs in the child
// before the first pass only (the cache eviction). The limit is per pass, in seconds;
// 0 means none.
inline ForkedRun run_forked(const std::function<long long()>& task, const std::function<void()>& before_first,
                            int reps, int timeout_s) {
    int fds[2];
    if (pipe(fds) != 0) {
        std::perror("pipe");
        std::exit(1);
    }
    const pid_t pid = fork();
    if (pid < 0) {
        std::perror("fork");
        std::exit(1);
    }
    if (pid == 0) {  // the child
        ::close(fds[0]);
        struct rlimit no_core {0, 0};  // no core file if the method crashes
        setrlimit(RLIMIT_CORE, &no_core);
        before_first();
        for (int r = 0; r < reps; ++r) {
            const auto t0 = std::chrono::steady_clock::now();
            const PassResult result{0, task()};
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const PassResult reported{seconds, result.count};
            if (::write(fds[1], &reported, sizeof reported) != sizeof reported) std::_Exit(3);
        }
        std::fflush(stdout);
        std::_Exit(0);
    }
    ::close(fds[1]);
    ForkedRun run;
    for (int r = 0; r < reps; ++r) {
        struct pollfd pfd {fds[0], POLLIN, 0};
        const int ready = ::poll(&pfd, 1, timeout_s > 0 ? timeout_s * 1000 : -1);
        if (ready == 0) {
            run.timed_out = true;
            break;
        }
        PassResult reported;
        if (ready < 0 || ::read(fds[0], &reported, sizeof reported) != sizeof reported) {
            run.failed = true;
            break;
        }
        run.passes.push_back(reported);
    }
    if (run.timed_out || run.failed) ::kill(pid, SIGKILL);
    int status = 0;
    ::waitpid(pid, &status, 0);
    ::close(fds[0]);
    if (!run.timed_out && run.passes.size() != static_cast<size_t>(reps)) run.failed = true;
    return run;
}

// The first pass (right after the caches were evicted) and the ones without eviction.
struct PassStats {
    double cold = 0, min = 0, med = 0, mean = 0;
    size_t warm = 0;
};

inline PassStats pass_stats(const std::vector<PassResult>& passes) {
    PassStats s;
    if (passes.empty()) return s;
    s.cold = passes[0].seconds;
    std::vector<double> warm;
    for (size_t i = 1; i < passes.size(); ++i) warm.push_back(passes[i].seconds);
    if (warm.empty()) warm.push_back(passes[0].seconds);
    s.warm = passes.size() - 1;
    std::sort(warm.begin(), warm.end());
    s.min = warm.front();
    s.med = warm.size() % 2 ? warm[warm.size() / 2] : (warm[warm.size() / 2 - 1] + warm[warm.size() / 2]) / 2;
    for (double x : warm) s.mean += x;
    s.mean /= static_cast<double>(warm.size());
    return s;
}
