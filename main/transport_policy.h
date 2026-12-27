#pragma once
#include "control_lease.h"
#include "job_commands.h"

// Called under the policy guard by both REST and BLE. STOP is handled first,
// before parsing unrelated fields or requiring a lease.
static inline bool has_energy_control_field(cJSON *root) {
    static const char *const names[] = {
        "work_on", "work_mode", "set_temp", "safe_stop", "emergency_stop", "pause_job",
        "isrunning", "preheat_running", "dryout_running", "health_test_running",
        "scheduled_preheat_enabled", "keep_warm_active", "pickup_active",
        "tempering_enabled", "clear_heater_fault"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (cJSON_GetObjectItemCaseSensitive(root, names[i])) return true;
    return false;
}

static inline bool has_session_mutation(cJSON *root) {
    for (cJSON *item = root ? root->child : NULL; item; item = item->next) {
        const char *name = item->string;
        if (!name) continue;
        if (strcmp(name, "lease_id") != 0 &&
            strcmp(name, "expected_revision") != 0 &&
            strcmp(name, "takeover") != 0) return true;
    }
    return false;
}

static inline uint32_t requested_revision(cJSON *root) {
    cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "expected_revision");
    return cJSON_IsNumber(item) && item->valuedouble >= 0.0 &&
           item->valuedouble < (double)UINT32_MAX &&
           item->valuedouble == (double)(uint32_t)item->valuedouble
        ? (uint32_t)item->valuedouble : SHU1_CONTROL_REVISION_ANY;
}

static inline bool has_valid_revision(cJSON *root) {
    return requested_revision(root) != SHU1_CONTROL_REVISION_ANY;
}

static inline const char *requested_lease(cJSON *root) {
    cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "lease_id");
    return cJSON_IsString(item) ? item->valuestring : NULL;
}

static inline void apply_safe_stop(shu1_settings_t *st) {
    shu1_settings_stop(st);
    st->preheat_complete_pending = false;
    st->dryout_complete_pending = false;
    st->health_test_result = SHU1_HEALTH_RESULT_ABORTED;
    st->health_test_complete_pending = false;
    st->tempering_enabled = false;
    st->tempering_current_target_c = 0;
    st->tempering_complete_pending = false;
    st->scheduled_preheat_started_pending = false;
    st->pickup_pending = false;
    st->work_mode = SHU1_MODE_AUTO;
}

static inline shu1_control_result_t shu1_admit_command(cJSON *root,
        shu1_control_source_t source, const shu1_settings_t *st,
        bool was_work_on, bool preferences, char *issued_lease, volatile bool *proven) {
    const uint32_t revision = requested_revision(root);
    if (preferences) return shu1_control_preference(revision);
    shu1_control_snapshot_t ctl;
    shu1_control_snapshot(&ctl);
    if ((ctl.owner == SHU1_CONTROL_FLUID || st->fluid_job) && !shu1_explicit_job_start(root))
        return SHU1_CONTROL_BUSY;
    const bool active = st->work_on || st->scheduled_preheat_enabled;
    if (!active && has_energy_control_field(root)) {
        shu1_control_release_any();
        if (proven) *proven = false;
        return SHU1_CONTROL_OK;
    }
    if (!has_session_mutation(root) || (!active && ctl.owner == SHU1_CONTROL_NONE))
        return SHU1_CONTROL_OK;
    if (proven) *proven = false;
    if (revision == SHU1_CONTROL_REVISION_ANY) return SHU1_CONTROL_STALE;
    const bool takeover = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "takeover"));
    shu1_control_result_t result;
    if (!was_work_on || ctl.owner == SHU1_CONTROL_NONE)
        result = shu1_control_claim(source, takeover || !was_work_on, revision, issued_lease);
    else if (ctl.owner == source)
        result = shu1_control_authorize(source, requested_lease(root), revision);
    else if (takeover)
        result = shu1_control_claim(source, true, revision, issued_lease);
    else return SHU1_CONTROL_BUSY;
    if (proven) *proven = result == SHU1_CONTROL_OK;
    return result;
}
