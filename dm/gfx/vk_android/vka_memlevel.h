// The image cache's memory levels and age-based eviction (DM_VK_IMG_AGE; vka_tex.c img_age_evict_locked), free of Vulkan so a unit test on Linux can check it
// (dm/host/tests/t_android_memlevel.c).
// The cache's limit (vka_texlimit.h) answers "how much can the device hold right now": below it nothing is taken back, however long an image has gone unused, so a
// game that walks through areas keeps every area's textures until the phone runs short, and then evicts in one burst. This adds a budget from the device's memory
// (MemTotal) with three levels and lets images that have gone unused for a long time go before that point, the older the more memory is used:
//   normal   images at or under the normal budget (DM_VK_IMG_BUDGET_MB, default an eighth of MemTotal, never under 512 MiB): nothing is taken back;
//   burst    over normal, up to 1.5x: images unused for VKML_AGE_BURST frames or more go, oldest first, down to the normal budget;
//   critical over 1.5x: images unused for VKML_AGE_CRITICAL frames or more go, oldest first, down to the normal budget;
//   over 2x the normal budget the age falls to VKML_AGE_OVER.
// The budgets stay under the measured limit (normal at most half of it, burst three quarters), so the age eviction always acts before the limit's own. Only images the
// host can make again from guest memory go (an upload's content): never a GPU-written one, a held one or one a video plays into, as vktl_evictable decides, and never game
// memory (pools stay the game's). The rest of the rules (when, how many at once) are vka_tex.c's.
#ifndef VKA_MEMLEVEL_H
#define VKA_MEMLEVEL_H
#include <stdint.h>

#define VKML_MIB (1ull << 20)
#define VKML_FLOOR (512 * VKML_MIB)   // the normal budget's floor
enum { VKML_NORMAL = 0, VKML_BURST = 1, VKML_CRITICAL = 2, VKML_OVER = 3, VKML_N };
enum { VKML_AGE_BURST = 1800,     // frames unused (30-60 s at 60-30 fps) before an image goes over the normal budget
       VKML_AGE_CRITICAL = 300,   // ... over 1.5x the normal budget (5-10 s)
       VKML_AGE_OVER = 60,        // ... over 2x (1-2 s; still far past the working set's 8 frames, vka_texlimit.h VKTL_WS_FRAMES)
       VKML_MAX_EVICT = 256 };    // images taken back in one pass at most (the rest at the next one), so one frame does not pay for a whole area

typedef struct { uint64_t normal, burst, critical; } vkml_budget;

// The budgets: normal from override (bytes; 0 = an eighth of mem_total), burst 1.5x, critical 2x, all under limit (the cache's measured limit, 0 = not known)
static inline vkml_budget vkml_budgets(uint64_t mem_total, uint64_t override, uint64_t limit) {
    vkml_budget b;
    b.normal = override ? override : mem_total / 8;
    if (b.normal < VKML_FLOOR) b.normal = VKML_FLOOR;
    b.burst = b.normal + b.normal / 2;
    b.critical = 2 * b.normal;
    if (limit) {
        if (b.normal > limit / 2) b.normal = limit / 2;
        if (b.burst > limit / 4 * 3) b.burst = limit / 4 * 3;
        if (b.critical > limit) b.critical = limit;
        if (b.burst < b.normal) b.burst = b.normal;
        if (b.critical < b.burst) b.critical = b.burst;
    }
    return b;
}
// The level of bytes of images against the budgets
static inline int vkml_level(uint64_t bytes, const vkml_budget *b) {
    if (bytes <= b->normal) return VKML_NORMAL;
    if (bytes <= b->burst) return VKML_BURST;
    if (bytes <= b->critical) return VKML_CRITICAL;
    return VKML_OVER;
}
// The frames an image must have gone unused to be taken back at a level (0: none is)
static inline uint64_t vkml_min_age(int level) {
    return level == VKML_BURST ? VKML_AGE_BURST : level == VKML_CRITICAL ? VKML_AGE_CRITICAL : level == VKML_OVER ? VKML_AGE_OVER : 0;
}
// Whether an image last used in frame last may go at frame cur and this level (the caller has checked it can be made again: vktl_evictable, not GPU-written)
static inline int vkml_old_enough(uint64_t cur, uint64_t last, int level) {
    uint64_t a = vkml_min_age(level);
    return a && last && cur > last && cur - last >= a;
}
static inline const char *vkml_name(int level) {
    static const char *const n[VKML_N] = {"normal", "burst", "critical", "over critical"};
    return level >= 0 && level < VKML_N ? n[level] : "?";
}
#endif
