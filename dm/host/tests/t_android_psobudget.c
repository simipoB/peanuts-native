// The frame path's bounded wait for a pipeline made in the background (dm/gfx/vk_android/vka_psobudget.h; vka_pso.c bw_wait): the switch's value, the budget
// shared by a frame's waits, and a new frame starting with the whole budget
#include <stdio.h>
#include "../../gfx/vk_android/vka_psobudget.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    const uint64_t MS = 1000000ull;
    CHECK(vkpb_budget_ns(-1) == VKPB_DEFAULT_MS * MS, "not set: the default");
    CHECK(vkpb_budget_ns(0) == 0, "0: off");
    CHECK(vkpb_budget_ns(5) == 5 * MS, "5 ms");
    CHECK(vkpb_budget_ns(100000) == VKPB_MAX_MS * MS, "clamped");

    vkpb_state s = {0};
    uint64_t b = 8 * MS;
    CHECK(vkpb_left(&s, 1, b) == b, "a new frame: the whole budget");
    vkpb_charge(&s, 1, 3 * MS);
    CHECK(vkpb_left(&s, 1, b) == 5 * MS, "3 ms spent: 5 left");
    vkpb_charge(&s, 1, 5 * MS);
    CHECK(vkpb_left(&s, 1, b) == 0, "spent: skip at once");
    vkpb_charge(&s, 1, 2 * MS);   // (a wait may run past what was left by the wakeup's lateness)
    CHECK(vkpb_left(&s, 1, b) == 0, "over: still nothing");
    CHECK(vkpb_left(&s, 2, b) == b, "the next frame: the whole budget again");
    vkpb_charge(&s, 3, 1 * MS);
    CHECK(s.frame == 3 && s.spent_ns == 1 * MS, "a charge to a new frame resets first");
    CHECK(vkpb_left(&s, 3, 0) == 0, "budget 0: never wait");

    if (fails) { printf("t_android_psobudget: %d failed\n", fails); return 1; }
    printf("t_android_psobudget: ok\n");
    return 0;
}
