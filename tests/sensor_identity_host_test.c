#include <assert.h>
#include "sensor_identity.h"

static shu1_identity_t ramp(float a, float b, bool on) {
    shu1_identity_t w = {0};
    for (int t=0; t<=120; ++t)
        shu1_identity_step(&w, 25+a*t, 25+b*t, true, true, on, (int64_t)t*1000000);
    return w;
}
int main(void) {
    shu1_identity_t w = ramp(0.02f, 0.2f, true);
    assert(w.result == SHU1_ID_NORMAL_CANDIDATE);
    w = ramp(0.2f, 0.02f, true);
    assert(w.result == SHU1_ID_SWAPPED_CANDIDATE);
    w = ramp(0.01f, 0.06f, true); // much slower, still relative evidence
    assert(w.result == SHU1_ID_NORMAL_CANDIDATE);
    w = ramp(0.1f, 0.1f, true); assert(w.result == SHU1_ID_UNKNOWN);
    w = ramp(0, 0.5f, true); assert(w.result == SHU1_ID_UNKNOWN); // frozen loser
    w = ramp(-0.01f, 0.5f, true); assert(w.result == SHU1_ID_UNKNOWN); // door drop
    w = ramp(0.02f, 0.2f, false); assert(w.result == SHU1_ID_UNKNOWN);
    shu1_identity_step(&w, 25, 25, true, true, false, 121000000);
    assert(w.result == SHU1_ID_INCONCLUSIVE);
    shu1_identity_step(&w, 25, 25, true, false, false, 122000000);
    assert(w.result == SHU1_ID_UNKNOWN && !w.tracking);
    shu1_identity_step(&w, 60, 70, true, true, true, 123000000);
    assert(w.result == SHU1_ID_INCONCLUSIVE);
    w = (shu1_identity_t){0};
    shu1_identity_step(&w, 25, 25, true, true, false, 0);
    shu1_identity_step(&w, 25, 26, true, true, true, 3000000);
    assert(w.result == SHU1_ID_INCONCLUSIVE); // missing acquisition interval
    w = ramp(0.02f, 0.2f, true);
    shu1_identity_step(&w, NAN, 30, false, true, true, 121000000);
    assert(w.result == SHU1_ID_INCONCLUSIVE); // invalid clears candidate
    w = (shu1_identity_t){0};
    for (int t=0; t<100; ++t) {
        float spike = t==20 ? 10.0f : 0.0f;
        shu1_identity_step(&w, 25, 25+spike, true, true, true, (int64_t)t*1000000);
    }
    assert(w.result == SHU1_ID_UNKNOWN); // single spike cannot identify
    w = (shu1_identity_t){0};
    for (int t=0; t<100; ++t)
        shu1_identity_step(&w, 25+(t%2)*0.05f, 25+(t%3)*0.04f,
                           true, true, true, (int64_t)t*1000000);
    assert(w.result == SHU1_ID_UNKNOWN); // noise
    w = ramp(0.02f, 0.2f, true);
    for (int t=121; t<=180; ++t)
        shu1_identity_step(&w, 27.4f+3.0f*(t-120), 49+0.02f*(t-120),
                           true, true, true, (int64_t)t*1000000);
    assert(w.result == SHU1_ID_CONFLICT); // never silently reverse a candidate
    w = (shu1_identity_t){0};
    for (int t=0; t<100; ++t)
        shu1_identity_step(&w, 25+0.02f*t, 25+0.2f*t, true, true,
                           t%4 != 0, (int64_t)t*1000000);
    assert(w.result == SHU1_ID_UNKNOWN); // fragmented ON cannot bridge windows
    w = (shu1_identity_t){0};
    for (int t=0; t<=40; ++t)
        shu1_identity_step(&w, t ? 25.5f : 25, t>1 ? 25+0.4f*(t-1) : 25,
                           true, true, t>1, (int64_t)t*1000000);
    assert(w.result == SHU1_ID_UNKNOWN); // slow channel moved only before ON
    return 0;
}
