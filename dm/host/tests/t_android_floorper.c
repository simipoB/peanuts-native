// vka_floorper.h: the present period a game holds, the GPU clock floor's target (DM_VK_GPU_FLOOR_FIXED)
#include <stdio.h>
#include "../../gfx/vk_android/vka_floorper.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define P30 33333333ll
#define P60 16666667ll
#define P20 50000000ll

static int64_t run(vkfp_state *s, int64_t p, int n) { int64_t a = 0; for (int i = 0; i < n; i++) a = vkfp_feed(s, p); return a; }

int main(void) {
    vkfp_state s = {0};
    // a fixed 30 fps game: no target before 600 presents, then its own period
    CHECK(run(&s, P30, VKFP_HOLD - 1) == 0, "599 presents at 30: not yet");
    CHECK(vkfp_feed(&s, P30) == P30, "600 presents at 30: aims at 33.3 ms");
    CHECK(vkfp_feed(&s, P30 + P30 / 100) == P30, "within 2 %%: still held, aims at the held period");
    // an interval change breaks the run, and it takes 600 again
    CHECK(vkfp_feed(&s, P20) == 0, "a present at 20 fps: no target");
    CHECK(run(&s, P30, VKFP_HOLD - 1) == 0, "back at 30: 599 not yet");
    CHECK(vkfp_feed(&s, P30) == P30, "back at 30: 600 again");

    // a dynamic game (DKB): 30 qualified first, then held at 20 for long: 20 is not its shortest, so no target (the shortest-period rule keeps the clock up)
    vkfp_state d = {0};
    run(&d, P30, 100);
    CHECK(run(&d, P20, 5000) == 0, "held at 20 after 30: no target");
    CHECK(run(&d, P30, VKFP_HOLD) == P30, "back at 30 for 600: aims at 30");

    // a game that showed a 60 fps menu: its shortest is 16.7, the 30 fps gameplay is not its shortest, the old rule stays
    vkfp_state m = {0};
    run(&m, P60, 200);
    CHECK(run(&m, P30, 5000) == 0, "60 menu then 30: no target");
    // a short burst (under 60 presents) of 60 does not count as asked for
    vkfp_state b = {0};
    run(&b, P60, 30);
    CHECK(run(&b, P30, VKFP_HOLD) == P30, "a 30-present 60 burst does not count");

    // a 60 fps game: the old rule gives the same, no target
    vkfp_state g = {0};
    CHECK(run(&g, P60, 5000) == 0, "60 fps: nothing to do");
    // a 20 fps-only game: capped at 30
    vkfp_state t = {0};
    CHECK(run(&t, P20, VKFP_HOLD) == VKFP_MAX_NS, "20 fps only: capped at 33.3 ms");
    // out-of-range periods reset
    CHECK(vkfp_feed(&t, 0) == 0 && vkfp_feed(&t, P20) == 0, "a zero period breaks the run");

    printf("t_android_floorper: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
