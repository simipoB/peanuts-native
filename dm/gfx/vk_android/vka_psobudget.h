// The frame path's bounded wait for a pipeline a background thread is making (DM_VK_PSO_WAIT_MS; vka_pso.c bw_wait), as pure logic, free of Android and Vulkan so a
// unit test on Linux can check it (dm/host/tests/t_android_psobudget.c).
// With the asynchronous threads on (DM_VK_PSO_ASYNC), a draw or dispatch whose pipeline is not there yet was skipped at once, though many such pipelines are done
// a few milliseconds later (a cache hit the background thread finds, a link from parts it already has). The frame path now waits for that pipeline, but only out of
// a budget per frame shared by all its draws and dispatches: once the frame has waited the budget, every other draw whose pipeline is missing is skipped at once, as
// before. A frame then costs at most the budget more than it did (brief pop-in instead of a hitch). The budget is the replay thread's (one frame at a time).
#ifndef VKA_PSOBUDGET_H
#define VKA_PSOBUDGET_H
#include <stdint.h>

enum { VKPB_DEFAULT_MS = 8,    // DM_VK_PSO_WAIT_MS's default: the frame path waits at most this long in all per frame
       VKPB_MAX_MS = 100,      // ... and the most it may ask for
       VKPB_LOG_S = 10 };      // the summary line's period (seconds)

typedef struct {
    uint64_t frame;      // the frame the spent time belongs to
    uint64_t spent_ns;   // waited in that frame
} vkpb_state;

// The budget in ns from the switch's value in ms (< 0: not set, the default; 0: off, no wait)
static inline uint64_t vkpb_budget_ns(int ms) {
    if (ms < 0) ms = VKPB_DEFAULT_MS;
    if (ms > VKPB_MAX_MS) ms = VKPB_MAX_MS;
    return (uint64_t)ms * 1000000ull;
}
// What frame may still wait, in ns (0: skip at once). A new frame starts with the whole budget
static inline uint64_t vkpb_left(vkpb_state *s, uint64_t frame, uint64_t budget_ns) {
    if (s->frame != frame) { s->frame = frame; s->spent_ns = 0; }
    return s->spent_ns >= budget_ns ? 0 : budget_ns - s->spent_ns;
}
// A wait of ns in frame: charged to that frame's budget
static inline void vkpb_charge(vkpb_state *s, uint64_t frame, uint64_t ns) {
    if (s->frame != frame) { s->frame = frame; s->spent_ns = 0; }
    s->spent_ns += ns;
}
#endif
