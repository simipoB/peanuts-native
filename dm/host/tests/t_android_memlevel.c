// The image cache's memory levels and age-based eviction (dm/gfx/vk_android/vka_memlevel.h; vka_tex.c img_age_evict_locked): the budgets from MemTotal and under
// the measured limit, the levels' edges, and the age each level takes back
#include <stdio.h>
#include "../../gfx/vk_android/vka_memlevel.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    const uint64_t G = 1024 * VKML_MIB;
    vkml_budget b = vkml_budgets(12 * G, 0, 0);   // a 12 GB phone, no limit known
    CHECK(b.normal == 12 * G / 8 && b.burst == b.normal * 3 / 2 && b.critical == 2 * b.normal, "12 GB: %llu %llu %llu", (unsigned long long)b.normal, (unsigned long long)b.burst, (unsigned long long)b.critical);
    b = vkml_budgets(2 * G, 0, 0);
    CHECK(b.normal == VKML_FLOOR, "the floor");
    b = vkml_budgets(12 * G, 1000 * VKML_MIB, 0);
    CHECK(b.normal == 1000 * VKML_MIB, "the override");
    b = vkml_budgets(12 * G, 0, 2 * G);   // a measured limit under the budgets: they follow it
    CHECK(b.normal == G && b.burst == 2 * G / 4 * 3 && b.critical == 2 * G, "under the limit: %llu %llu %llu", (unsigned long long)b.normal, (unsigned long long)b.burst, (unsigned long long)b.critical);
    CHECK(b.normal <= b.burst && b.burst <= b.critical, "ordered");
    b = vkml_budgets(16 * G, 0, 64 * G);   // a limit far above: no effect
    CHECK(b.normal == 2 * G, "a high limit");

    b = (vkml_budget){100, 150, 200};
    CHECK(vkml_level(0, &b) == VKML_NORMAL && vkml_level(100, &b) == VKML_NORMAL, "normal");
    CHECK(vkml_level(101, &b) == VKML_BURST && vkml_level(150, &b) == VKML_BURST, "burst");
    CHECK(vkml_level(151, &b) == VKML_CRITICAL && vkml_level(200, &b) == VKML_CRITICAL, "critical");
    CHECK(vkml_level(201, &b) == VKML_OVER, "over");

    CHECK(!vkml_old_enough(100000, 1, VKML_NORMAL), "normal takes nothing back");
    CHECK(vkml_old_enough(10000, 10000 - VKML_AGE_BURST, VKML_BURST), "burst: exactly the age");
    CHECK(!vkml_old_enough(10000, 10000 - VKML_AGE_BURST + 1, VKML_BURST), "burst: a frame younger");
    CHECK(vkml_old_enough(10000, 10000 - VKML_AGE_CRITICAL, VKML_CRITICAL), "critical");
    CHECK(vkml_old_enough(10000, 10000 - VKML_AGE_OVER, VKML_OVER), "over");
    CHECK(!vkml_old_enough(10000, 0, VKML_OVER), "never used: not this rule's");
    CHECK(!vkml_old_enough(10, 20, VKML_OVER), "used after cur (another counter): kept");
    CHECK(VKML_AGE_BURST > VKML_AGE_CRITICAL && VKML_AGE_CRITICAL > VKML_AGE_OVER && VKML_AGE_OVER > 8, "the ages fall with the level, all past the working set");

    if (fails) { printf("t_android_memlevel: %d failed\n", fails); return 1; }
    printf("t_android_memlevel: ok\n");
    return 0;
}
