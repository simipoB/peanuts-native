// The phone's big cores, for the pipeline threads that run before and beside the game's loading (DM_VK_PREWARM_BIG; vka_pso.c pw_start, pp_prepare, gate_cap), as pure
// logic free of Android and Vulkan so a unit test on Linux can check it (dm/host/tests/t_android_bigcores.c).
// A phone SoC has two or three kinds of core; the kernel gives each one a capacity (/sys/devices/system/cpu/cpu<N>/cpu_capacity, 1024 for the fastest) or, on an
// older kernel, only its top clock (cpufreq/cpuinfo_max_freq). A core counts as big when its value is more than half the largest: the prime and performance cores of
// a 1+3+4 or 2+6 design, not the efficiency ones. Pipeline compiles are long single-threaded jobs, so a pool of that many threads is what the phone can run at full
// speed at once; more threads only land on the little cores or take turns.
#ifndef VKA_BIGCORES_H
#define VKA_BIGCORES_H

enum { VKBC_MAX_THREADS = 8,   // the most threads the pool asks for
       VKBC_MIN_THREADS = 2 }; // ... and the fewest (a phone whose values are all unknown still gets two)

// The big cores among n values (capacity or top clock; 0 = not known, not counted). 0 when none is known
static inline int vkbc_count(const unsigned *v, int n) {
    unsigned mx = 0;
    for (int i = 0; i < n; i++) if (v[i] > mx) mx = v[i];
    if (!mx) return 0;
    int c = 0;
    for (int i = 0; i < n; i++) if (v[i] && 2u * v[i] > mx) c++;
    return c;
}
// The pool's threads for big cores (0 = not known: the online cores' count, n_online, instead), within VKBC_MIN_THREADS..VKBC_MAX_THREADS
static inline int vkbc_threads(int big, int n_online) {
    int t = big > 0 ? big : n_online;
    if (t < VKBC_MIN_THREADS) t = VKBC_MIN_THREADS;
    if (t > VKBC_MAX_THREADS) t = VKBC_MAX_THREADS;
    return t;
}
#endif
