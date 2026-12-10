// PEANUTS: the thermal governor's stages (dm/gfx/vk_android/vka_thermgov.h, DM_THERMAL_GOV)
#include <stdio.h>
#include <stdlib.h>
#include "../gfx/vk_android/vka_thermgov.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } } while (0)
#define S 1000000000ll
static float NaN(void) { return __builtin_nanf(""); }

int main(void) {
    vktg_state s = {0}; int64_t t = 0;
    // no headroom: nothing happens
    for (int i = 0; i < 100; i++) CHECK(vktg_feed(&s, NaN(), t += S) == 0, "no reading: stage 0");
    CHECK(vktg_feed(&s, 0.5f, t += S) == 0, "cool: stage 0");
    // up at once, straight to the stage the forecast is in
    CHECK(vktg_feed(&s, 0.81f, t += S) == 1, "0.81: stage 1");
    CHECK(vktg_feed(&s, 0.98f, t += S) == 3, "0.98: stage 3 at once");
    // a NaN in between keeps the stage
    CHECK(vktg_feed(&s, NaN(), t += S) == 3, "NaN keeps stage 3");
    // inside the margin: no calm spell starts
    for (int i = 0; i < 40; i++) CHECK(vktg_feed(&s, 0.95f, t += S) == 3, "0.95 (within 0.03 of 0.97): stays 3");
    // below the margin: 30 s, then one stage down
    int i; for (i = 0; i < 31 && vktg_feed(&s, 0.70f, t += S) == 3; i++) ;
    CHECK(i == 30, "down from 3 after 30 s of calm (took %d s)", i + 1);
    CHECK(s.stage == 2, "one stage at a time: 2");
    for (i = 0; i < 31 && vktg_feed(&s, 0.70f, t += S) == 2; i++) ;
    CHECK(i == 29 || i == 30, "the next stage needs another 30 s (took %d s)", i + 1);
    CHECK(s.stage == 1, "then 1");
    // a hot reading during the calm spell restarts it
    for (int k = 0; k < 20; k++) vktg_feed(&s, 0.70f, t += S);
    CHECK(vktg_feed(&s, 0.85f, t += S) == 1, "0.85 at stage 1: stays");
    for (i = 0; i < 31 && vktg_feed(&s, 0.70f, t += S) == 1; i++) ;
    CHECK(i >= 29, "the calm spell restarted after the hot reading (took %d s)", i + 1);
    CHECK(s.stage == 0, "back to 0");
    // a stale forecast (60 s of NaN after readings) goes back to 0
    vktg_feed(&s, 0.92f, t += S); CHECK(s.stage == 2, "0.92: stage 2");
    for (int k = 0; k < 59; k++) vktg_feed(&s, NaN(), t += S);
    CHECK(s.stage == 2, "59 s without a reading: still 2");
    vktg_feed(&s, NaN(), t += S); CHECK(s.stage == 0, "60 s without a reading: 0");
    // a negative value (an error) is no reading
    CHECK(vktg_feed(&s, -1.0f, t += S) == 0, "negative: no reading");
    // thresholds
    CHECK(vktg_target(0.799f) == 0 && vktg_target(0.80f) == 1 && vktg_target(0.90f) == 2 && vktg_target(0.97f) == 3, "thresholds 0.80 / 0.90 / 0.97");
    printf("t_android_thermgov: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
