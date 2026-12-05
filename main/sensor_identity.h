/* SnapHeater U1 — experimental passive thermistor identity observer. MIT.
 * Candidate only: NEVER use this result to remap sensors or admit heating.
 * Bounds below are engineering hypotheses, not hardware-qualified constants.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef enum {
    SHU1_ID_UNKNOWN, SHU1_ID_NORMAL_CANDIDATE, SHU1_ID_SWAPPED_CANDIDATE,
    SHU1_ID_CONFLICT, SHU1_ID_INCONCLUSIVE
} shu1_identity_result_t;

typedef struct {
    float baseline[2], window[2];
    int64_t previous_us, window_us, started_us;
    unsigned votes, candidate;
    bool tracking;
    shu1_identity_result_t result;
} shu1_identity_t;

static inline void shu1_identity_step(shu1_identity_t *w, float a, float b,
    bool valid, bool job, bool applied_on, int64_t now) {
    if (!job) { *w = (shu1_identity_t){0}; return; }
    if (!valid || !isfinite(a) || !isfinite(b)) {
        w->tracking = false; w->votes = 0; w->candidate = 0;
        w->result = SHU1_ID_INCONCLUSIVE;
        return;
    }
    if (w->result == SHU1_ID_INCONCLUSIVE || w->result == SHU1_ID_CONFLICT) return;
    if (!w->tracking) {
        /* Warm starts cannot establish a useful cold-start baseline. */
        if (a > 40.0f || b > 40.0f || fabsf(a-b) > 5.0f || now < 0) {
            w->result = SHU1_ID_INCONCLUSIVE; return;
        }
        w->baseline[0] = w->window[0] = a;
        w->baseline[1] = w->window[1] = b;
        w->started_us = w->previous_us = w->window_us = now;
        w->tracking = true;
        return;
    }
    if (now <= w->previous_us || now - w->previous_us > INT64_C(1500000)) {
        w->result = SHU1_ID_INCONCLUSIVE; return;
    }
    w->previous_us = now;
    if (now - w->started_us > INT64_C(120000000) && w->result == SHU1_ID_UNKNOWN) {
        w->result = SHU1_ID_INCONCLUSIVE; return;
    }
    /* Upcoming demand is not evidence of energy already applied. OFF intervals
     * cannot vote; do not bridge them with a window containing residual heat. */
    if (!applied_on) {
        w->baseline[0] = a; w->baseline[1] = b;
        w->window[0] = a; w->window[1] = b; w->window_us = now;
        w->votes = 0; w->candidate = 0;
        return;
    }
    if (now - w->window_us < INT64_C(5000000)) return;
    float rise[2] = {a-w->window[0], b-w->window[1]};
    float gain[2] = {a-w->baseline[0], b-w->baseline[1]};
    w->window[0] = a; w->window[1] = b; w->window_us = now;
    unsigned candidate = 0;
    for (unsigned fast = 0; fast < 2; ++fast) {
        unsigned slow = 1-fast;
        /* Both channels must move: a frozen loser must not validate a winner.
         * Falling windows (e.g. an open door) cannot provide identity evidence.
         * Absolute gains reject noise; ratios allow different heating speeds. */
        if (rise[slow] >= 0.0f && rise[fast] >= 0.2f &&
            rise[fast] >= 3.0f * fmaxf(rise[slow], 0.05f) &&
            gain[slow] >= 0.3f && gain[fast] >= 3.0f &&
            gain[fast] >= 3.0f * gain[slow])
            candidate = fast == 0 ? SHU1_ID_SWAPPED_CANDIDATE : SHU1_ID_NORMAL_CANDIDATE;
    }
    if (!candidate) { w->votes = 0; w->candidate = 0; return; }
    if (w->candidate != candidate) w->votes = 0;
    w->candidate = candidate;
    if (w->votes < 3) ++w->votes;
    if (w->votes == 3) {
        if (w->result == SHU1_ID_UNKNOWN) w->result = (shu1_identity_result_t)candidate;
        else if ((unsigned)w->result != candidate) w->result = SHU1_ID_CONFLICT;
    }
}
