// The present period a game holds, for the GPU clock floor's target (DM_VK_GPU_FLOOR_FIXED; vka_dev.c vka_floor_period_ns, fed by vka_perf.c vka_perf_frame), as pure
// logic free of Android and Vulkan so a unit test on Linux can check it (dm/host/tests/t_android_floorper.c).
// The floor aims at the game's shortest period, at most 16.7 ms, so a game with a dynamic present interval keeps the clock it needs to step back up (DKB, frame-rate.md).
// A game that only ever presents at one longer period (a fixed 30 fps game: interval 2 from its first frame, no 60 fps menu) then has a target it never misses by
// less than DM_VK_GPU_FLOOR_LO and never comes near: its frames take 20-30 ms against 16.7, the auto floor reads every frame as late and holds the highest clock.
// Here: once the game has presented at one period for VKFP_HOLD presents in a row, and that period is the shortest it has held for VKFP_QUALIFY presents in a row
// all session (so a game that once ran faster and fell back, DKB at 20 fps after 30, is not taken for a fixed one), the floor aims at that period, at most
// VKFP_MAX_NS. Any other period breaks the run and the shortest-period rule applies again until the next VKFP_HOLD presents at the shortest one.
#ifndef VKA_FLOORPER_H
#define VKA_FLOORPER_H
#include <stdint.h>

enum { VKFP_QUALIFY = 60,    // presents in a row at one period before it counts as one the game asked for (vka_perf.c's rule for the shortest period)
       VKFP_HOLD = 600 };    // ... and before a held period becomes the floor's target (20 s at 30 fps)
#define VKFP_MAX_NS 33333334ll    // the longest target: 30 fps
#define VKFP_MIN_NS 17000000ll    // a period at or under one 60 Hz vsync gives the same target as the shortest-period rule: nothing to do

typedef struct { int64_t cand, min_q; int run; } vkfp_state;

static inline int vkfp_same(int64_t a, int64_t b) { return a > 0 && b >= a - a / 50 && b <= a + a / 50; }   // within 2 %

// One present's period in ns (the period the game asked for). Returns the period the floor should aim at, 0 = none (the shortest-period rule)
static inline int64_t vkfp_feed(vkfp_state *s, int64_t p) {
    if (p < 4000000 || p > 200000000) { s->cand = 0; s->run = 0; return 0; }
    if (vkfp_same(s->cand, p)) s->run++; else { s->cand = p; s->run = 1; }
    if (s->run >= VKFP_QUALIFY && (!s->min_q || (s->cand < s->min_q && !vkfp_same(s->min_q, s->cand)))) s->min_q = s->cand;
    if (s->run >= VKFP_HOLD && vkfp_same(s->min_q, s->cand) && s->cand >= VKFP_MIN_NS) return s->cand > VKFP_MAX_NS ? VKFP_MAX_NS : s->cand;
    return 0;
}
#endif
