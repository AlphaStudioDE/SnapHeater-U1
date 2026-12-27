#pragma once
#include "app_state.h"
#include "app_config.h"
#include "cJSON.h"
#include <string.h>

// OFF is handled by each transport before these helpers. Only a complete,
// explicit start replaces a job; configuration-only writes never start heating.
static inline bool shu1_explicit_job_start(const cJSON *root) {
    const cJSON *mode = cJSON_GetObjectItemCaseSensitive(root, "work_mode");
    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "work_on")) &&
        cJSON_IsNumber(mode) && mode->valueint >= SHU1_MODE_AUTO &&
        mode->valueint <= SHU1_MODE_HEALTH_TEST;
}

// Only these settings can be changed without taking ownership of the job.
// Scheduling, calibration, session extensions and temperatures are excluded.
static inline bool shu1_preference_only(const cJSON *root) {
    static const char *const keys[] = {
        "virtual_door_detection_enabled","heat_soak_enabled","auto_material_profile_enabled",
        "material_mismatch_warning_enabled","pla_protection_enabled","pause_hold_enabled",
        "start_print_warning_enabled","airflow_detection_enabled","temp_history_enabled",
        "incident_report_enabled","local_only_mode","symbiont_mode_enabled",
        "symbiont_ventilation_allowed","symbiont_safe_control_enabled","symbiont_policy"
    };
    bool field = false;
    for (const cJSON *item = root->child; item; item = item->next) {
        const char *k = item->string;
        if (!k) return false;
        if (!strcmp(k,"expected_revision") || !strcmp(k,"lease_id") || !strcmp(k,"takeover")) continue;
        size_t i = 0;
        while (i < sizeof(keys)/sizeof(*keys) && strcmp(k,keys[i])) ++i;
        if (i == sizeof(keys)/sizeof(*keys)) return false;
        field = true;
    }
    return field;
}

static inline bool shu1_job_consistent(const shu1_settings_t *s, const cJSON *root) {
    if (!s->work_on || s->work_mode != SHU1_MODE_DRYING) return true;
    if (!s->drying_running || s->drying_end_ms <= 0) return false;
    const cJSON *set = cJSON_GetObjectItem(root,"set_temp");
    const cJSON *custom = cJSON_GetObjectItem(root,"custom_temp");
    const bool manual = s->drying_mode == SHU1_DRYING_CUSTOM;
    const int target = manual ? s->custom_temp_c : 55;
    if (target < 40 || target > 55 || s->target_temp_c != target) return false;
    if (set && (!cJSON_IsNumber(set) || set->valuedouble != target)) return false;
    if (manual && custom && (!cJSON_IsNumber(custom) || custom->valuedouble != target)) return false;
    return !shu1_explicit_job_start(root) || (set && (!manual || custom));
}

static inline void shu1_finish_job_command(shu1_settings_t *s, const cJSON *root, int64_t now_ms) {
    const cJSON *pause = cJSON_GetObjectItemCaseSensitive(root, "pause_job");
    if (cJSON_IsBool(pause) && s->work_on && !shu1_explicit_job_start(root)) {
        if (cJSON_IsTrue(pause) && !s->user_paused) {
            s->user_paused = true;
            s->user_pause_started_ms = now_ms;
        } else if (cJSON_IsFalse(pause) && s->user_paused) {
            int64_t elapsed = now_ms - s->user_pause_started_ms;
            if (elapsed < 0) elapsed = 0;
            int64_t *clocks[] = { &s->drying_end_ms, &s->preheat_hold_start_ms,
                &s->preheat_end_ms, &s->tempering_start_ms, &s->tempering_end_ms,
                &s->dryout_end_ms, &s->keep_warm_end_ms, &s->health_test_start_ms,
                &s->heat_soak_start_ms, &s->heat_soak_end_ms };
            for (unsigned i = 0; i < sizeof(clocks)/sizeof(clocks[0]); ++i)
                if (*clocks[i] > 0) *clocks[i] += elapsed;
            // The global safety session deadline is deliberately NOT extended.
            s->user_paused = false;
            s->user_pause_started_ms = 0;
        }
    }
    if (!shu1_explicit_job_start(root)) return;
    s->work_on = true;
    const cJSON *minutes = cJSON_GetObjectItemCaseSensitive(root, "drying_duration_min");
    if (s->work_mode == SHU1_MODE_DRYING && s->drying_running && cJSON_IsNumber(minutes)) {
        int duration = minutes->valueint;
        if (duration < 1) duration = 1;
        int limit=s->manual_session_max_min;
        if (limit<1 || limit>720) limit=720;
        if (duration > limit) duration = limit;
        s->drying_end_ms = now_ms + (int64_t)duration * 60000;
    }
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "tempering_start_now"))) {
        s->work_mode = SHU1_MODE_POWER_ON; // No printer-completion prerequisite.
        s->tempering_enabled = true;
        int start = s->target_temp_c;
        if (start < 0) start = 0;
        if (start > CONFIG_SHU1_MAX_TARGET_TEMP_C) start = CONFIG_SHU1_MAX_TARGET_TEMP_C;
        int end = s->tempering_end_temp_c;
        if (end < 0) end = 0;
        if (end > start) end = start;
        int duration = s->tempering_duration_min;
        if (duration < 1) duration = 1;
        if (duration > 240) duration = 240;
        s->tempering_start_temp_c = start;
        s->tempering_current_target_c = start;
        s->tempering_end_temp_c = end;
        s->tempering_duration_min = duration;
        s->tempering_start_ms = now_ms;
        s->tempering_end_ms = now_ms + (int64_t)duration * 60000;
        s->tempering_phase = SHU1_TEMPERING_ACTIVE;
        s->tempering_complete_pending = false;
    }
}
