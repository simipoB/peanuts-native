// The phone's big cores for the pipeline threads (dm/gfx/vk_android/vka_bigcores.h; vka_pso.c DM_VK_PREWARM_BIG): the count from capacities or top clocks of
// common designs, unknown values, and the pool's bounds
#include <stdio.h>
#include "../../gfx/vk_android/vka_bigcores.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    unsigned a[] = {325, 325, 325, 325, 828, 828, 828, 1024};   // 4 efficiency + 3 performance + 1 prime (capacity)
    CHECK(vkbc_count(a, 8) == 4, "1+3+4: %d", vkbc_count(a, 8));
    unsigned b[] = {870, 870, 870, 870, 870, 870, 1024, 1024};   // 6 performance + 2 prime
    CHECK(vkbc_count(b, 8) == 8, "2+6: %d", vkbc_count(b, 8));
    unsigned c[] = {1800000, 1800000, 1800000, 1800000, 1800000, 1800000, 2400000, 2400000};   // top clocks of an older kernel: 6 + 2
    CHECK(vkbc_count(c, 8) == 8, "clocks: %d", vkbc_count(c, 8));
    unsigned d[] = {500, 500, 500, 500, 1000, 1000, 1000, 1000};   // exactly half: not big
    CHECK(vkbc_count(d, 8) == 4, "half: %d", vkbc_count(d, 8));
    unsigned e[] = {0, 0, 0, 0};
    CHECK(vkbc_count(e, 4) == 0, "unknown");
    unsigned f[] = {0, 1024, 0, 1024};
    CHECK(vkbc_count(f, 4) == 2, "some unknown (offline): %d", vkbc_count(f, 4));
    CHECK(vkbc_threads(4, 8) == 4, "big cores");
    CHECK(vkbc_threads(0, 8) == 8, "unknown: online cores");
    CHECK(vkbc_threads(1, 8) == VKBC_MIN_THREADS, "at least two");
    CHECK(vkbc_threads(12, 12) == VKBC_MAX_THREADS, "at most eight");
    if (fails) { printf("t_android_bigcores: %d failed\n", fails); return 1; }
    printf("t_android_bigcores: ok\n");
    return 0;
}
