// PEANUTS: the thermal governor's stages (DM_THERMAL_GOV, default 1), pure logic for vka_perf.c and t_android_thermgov.c. Fed about once a second with the platform's
// thermal headroom forecast 10 s ahead (AThermal_getThermalHeadroom(mgr, 10): 1.0 is SEVERE, where the system starts throttling hard). A stage goes up at once when the
// forecast reaches its threshold, and down one stage at a time only after the forecast has stayed VKTG_MARGIN below the current stage's threshold for VKTG_CALM_NS, so a
// forecast that hovers at a threshold does not flap the clocks or the resolution:
//   1 at 0.80: the GPU clock floor's top at 50 % (vka_dev.c floor_top) and "headroom mode" (vka_thermgov_stage() >= 1 for the encoder and the chunk splits)
//   2 at 0.90: the dynamic resolution's GPU budget lowered (probe.c drs_budget) and coarse shading (DM_VK_VRS_COARSE's rate, vka_draw.c) where the driver has it
//   3 at 0.97: rates above 30 hold 30 (hle_nvn.c thermal_capped, the existing cap, without DM_THERMAL_CAP)
// A NaN or negative forecast is no reading (the platform has none, or it was asked again within a second): the stage stays. With no reading for VKTG_STALE_NS the stage
// goes to 0, and before the first reading it is 0: no headroom, no governor
#pragma once
#include <stdint.h>
#define VKTG_CALM_NS 30000000000ll
#define VKTG_STALE_NS 60000000000ll
#define VKTG_MARGIN 0.03f
typedef struct { int stage, have, calm; int64_t since, last_ok; } vktg_state;
static inline float vktg_threshold(int stage) { return stage >= 3 ? 0.97f : stage == 2 ? 0.90f : 0.80f; }
static inline int vktg_target(float h) { return h >= 0.97f ? 3 : h >= 0.90f ? 2 : h >= 0.80f ? 1 : 0; }
static inline int vktg_feed(vktg_state *s, float h, int64_t now) {
    if (h != h || h < 0) {   // no reading
        if (s->have && now - s->last_ok >= VKTG_STALE_NS) { s->stage = 0; s->calm = 0; s->have = 0; }
        return s->stage;
    }
    s->have = 1; s->last_ok = now;
    int t = vktg_target(h);
    if (t > s->stage) { s->stage = t; s->calm = 0; }
    else if (t < s->stage && h < vktg_threshold(s->stage) - VKTG_MARGIN) {
        if (!s->calm) { s->calm = 1; s->since = now; }
        else if (now - s->since >= VKTG_CALM_NS) { s->stage--; s->since = now; if (s->stage <= t) s->calm = 0; }   // one stage; the next needs another calm spell
    } else s->calm = 0;
    return s->stage;
}
