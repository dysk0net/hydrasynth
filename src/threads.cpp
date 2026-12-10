#include "threads.h"

#include <algorithm>
#include <cstdlib>

#if defined(__linux__)
#include <fstream>
#include <string>

#include <pthread.h>
#include <sched.h>
#endif

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <thread>
#endif

namespace hydra {

void preciseSleep(std::chrono::microseconds duration) {
#if defined(_WIN32)
    // Plain sleeps round up to the system timer period (up to 15.6 ms).
    struct Timer {
        HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        ~Timer() {
            if (handle)
                CloseHandle(handle);
        }
    };
    thread_local Timer timer;
    LARGE_INTEGER due;
    due.QuadPart = -10 * static_cast<LONGLONG>(duration.count());  // relative, 100 ns units
    if (timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE))
        WaitForSingleObject(timer.handle, INFINITE);
    else
        Sleep(1);
#else
    std::this_thread::sleep_for(duration);
#endif
}

#if defined(__linux__)
namespace {
// The core's relative capacity (1024 = the fastest), else its maximum clock,
// else 0 (unknown).
long coreCapacity(int cpu) {
    const std::string base = "/sys/devices/system/cpu/cpu" + std::to_string(cpu);
    for (const char* file : {"/cpu_capacity", "/cpufreq/cpuinfo_max_freq"}) {
        std::ifstream in(base + file);
        long value = 0;
        if (in >> value && value > 0)
            return value;
    }
    return 0;
}
}  // namespace
#endif

void initEmulatorThread(const char* name) {
#if defined(__linux__)
    pthread_setname_np(pthread_self(), name);
    if (std::getenv("HYDRA_ALL_CORES"))
        return;
    cpu_set_t allowed;
    if (pthread_getaffinity_np(pthread_self(), sizeof allowed, &allowed) != 0)
        return;
    long capacity[CPU_SETSIZE] = {}, fastest = 0;
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu)
        if (CPU_ISSET(cpu, &allowed)) {
            capacity[cpu] = coreCapacity(cpu);
            if (capacity[cpu] == 0)
                return;  // not known for every core: leave the affinity alone
            fastest = std::max(fastest, capacity[cpu]);
        }
    cpu_set_t fast;
    CPU_ZERO(&fast);
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu)
        if (CPU_ISSET(cpu, &allowed) && 2 * capacity[cpu] >= fastest)
            CPU_SET(cpu, &fast);
    if (CPU_COUNT(&fast) < CPU_COUNT(&allowed))
        pthread_setaffinity_np(pthread_self(), sizeof fast, &fast);
#elif defined(_WIN32)
    (void)name;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#if defined(THREAD_POWER_THROTTLING_CURRENT_VERSION)  // not in MinGW's headers
    // Keep Windows from treating the emulator as background work on efficiency cores.
    THREAD_POWER_THROTTLING_STATE throttling{};
    throttling.Version = THREAD_POWER_THROTTLING_CURRENT_VERSION;
    throttling.ControlMask = THREAD_POWER_THROTTLING_EXECUTION_SPEED;
    SetThreadInformation(GetCurrentThread(), ThreadPowerThrottling, &throttling, sizeof throttling);
#endif
#else
    (void)name;
#endif
}

}  // namespace hydra
