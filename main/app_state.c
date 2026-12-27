/*
 * SnapHeater U1
 * Copyright (c) 2026 Damian Borkowski
 * SPDX-License-Identifier: MIT
 */

#include "app_state.h"
#include "app_config.h"
#include "control_lease.h"
#include "safety_latch.h"
#include "fan_triac.h"
#include "ntc.h"
#include "thermal_limits.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "esp_timer.h"

static shu1_state_t g_state;
static SemaphoreHandle_t g_state_mutex;
static uint32_t g_command_epoch;
static SemaphoreHandle_t g_policy_mutex;
static bool g_maintenance;
static bool g_boot_pending;
void shu1_control_boot_pending(bool pending) {
    SHU1_CONTROL_GUARD(guard);
    g_boot_pending = pending;
}

shu1_control_guard_t shu1_control_guard_begin(void) {
    configASSERT(g_policy_mutex);
    xSemaphoreTake(g_policy_mutex, portMAX_DELAY);
    return (shu1_control_guard_t){ .held = true };
}
void shu1_control_guard_end(shu1_control_guard_t *guard) {
    if (guard && guard->held) {
        guard->held = false;
        xSemaphoreGive(g_policy_mutex);
    }
}
// Maintenance access requires the policy guard.
bool shu1_control_maintenance_active(void) { return g_maintenance; }
bool shu1_control_outputs_busy(void) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    bool busy = g_state.runtime.heater_output_on || g_state.runtime.fan_output_on;
    xSemaphoreGive(g_state_mutex);
    return busy || shu1_fan_triac_is_active();
}
bool shu1_control_start_allowed(void) {
    return !g_boot_pending && !g_maintenance && !shu1_safety_latch_is_set() &&
           !shu1_safety_latch_is_inhibited();
}
bool shu1_control_schedule_allowed(void) {
    shu1_control_snapshot_t owner;
    shu1_control_snapshot(&owner);
    return shu1_control_start_allowed() &&
           (owner.owner == SHU1_CONTROL_LOCAL_JOB ||
            (owner.lease_active && !shu1_control_lease_expired()));
}
// Caller holds the policy guard. Inspect the live fields without placing the
// runtime or history on the caller's stack. No flash or network operations.
static bool maintenance_cold(void) {
    if (g_boot_pending || (CONFIG_SHU1_ENABLE_FAN_TRIAC_CONTROL && !shu1_fan_triac_zero_cross_stats().signal_present) ||
        shu1_safety_latch_is_set() || shu1_safety_latch_is_inhibited() ||
        shu1_control_outputs_busy()) return false;
    const int64_t now = esp_timer_get_time()/1000;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const shu1_settings_t *s = &g_state.settings;
    const shu1_runtime_t *r = &g_state.runtime;
    const bool ready = !s->work_on && !s->user_paused && !s->scheduled_preheat_enabled &&
        !s->preheat_running && !s->drying_running && !s->dryout_running && !s->health_test_running &&
        !s->keep_warm_active && !s->pickup_active && s->tempering_phase != SHU1_TEMPERING_ACTIVE &&
        r->last_sensor_ms > 0 && now >= r->last_sensor_ms && now-r->last_sensor_ms <= 1500 &&
        r->ota_cold_since_ms > 0 && r->last_sensor_ms-r->ota_cold_since_ms >= 5000 &&
        r->chamber_sensor_status == SHU1_SENSOR_OK && r->ptc_sensor_status == SHU1_SENSOR_OK &&
        shu1_safety_temperature(r->chamber_instant_temp_c,shu1_ntc_get_offset_c(0)) < 30.0f &&
        shu1_safety_temperature(r->ptc_instant_temp_c,shu1_ntc_get_offset_c(1)) < 30.0f &&
        shu1_safety_temperature(r->chamber_temp_c,shu1_ntc_get_offset_c(0)) < 30.0f &&
        shu1_safety_temperature(r->ptc_temp_c,shu1_ntc_get_offset_c(1)) < 30.0f;
    xSemaphoreGive(g_state_mutex);
    return ready;
}
bool shu1_control_maintenance_ready(void) { return !g_maintenance && maintenance_cold(); }
bool shu1_control_maintenance_begin(void) {
    if (!shu1_control_maintenance_ready()) return false;
    g_maintenance = true;
    return true;
}
bool shu1_control_maintenance_still_safe(void) {
    SHU1_CONTROL_GUARD(guard);
    return g_maintenance && maintenance_cold();
}
void shu1_control_maintenance_end(void) { g_maintenance = false; }
bool shu1_control_checkpoint_begin(void) {
    // Small settings checkpoints, NOT OTA: allow a warm room, but no heat,
    // scheduled/paused work, active blower/purge, fault or stale sensors.
    if (shu1_safety_latch_is_set() || shu1_safety_latch_is_inhibited()) return false;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const shu1_runtime_t *r=&g_state.runtime;
    int64_t age=esp_timer_get_time()/1000-r->last_sensor_ms;
    bool ready=r->last_sensor_ms>0 && age>=0 && age<=1500 &&
        r->chamber_sensor_status==SHU1_SENSOR_OK && r->ptc_sensor_status==SHU1_SENSOR_OK &&
        shu1_safety_temperature(r->chamber_instant_temp_c,shu1_ntc_get_offset_c(0))<45.0f &&
        shu1_safety_temperature(r->ptc_instant_temp_c,shu1_ntc_get_offset_c(1))<45.0f;
    xSemaphoreGive(g_state_mutex);
    return ready && shu1_control_network_setup_begin();
}
bool shu1_control_network_setup_begin(void) {
    // Network setup and small checkpoints only need an idle controller.
    if (g_boot_pending || g_maintenance || shu1_control_outputs_busy()) return false;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const shu1_settings_t *s = &g_state.settings;
    const bool busy = s->work_on || s->user_paused || s->scheduled_preheat_enabled ||
        s->preheat_running || s->drying_running || s->dryout_running ||
        s->health_test_running || s->keep_warm_active || s->pickup_active ||
        s->tempering_phase == SHU1_TEMPERING_ACTIVE;
    xSemaphoreGive(g_state_mutex);
    if (busy) return false;
    g_maintenance = true;
    return true;
}
void shu1_settings_stop(shu1_settings_t *st) {
    st->fluid_job = false;
    st->pause_seen_start_ms = 0;
    ++st->job_id;
    st->user_paused = false;
    st->user_pause_started_ms = 0;
    st->work_on = false;
    st->output_safety_latch_armed = false;
    st->drying_running = false; st->drying_end_ms = 0;
    st->preheat_running = false; st->preheat_end_ms = 0;
    st->preheat_phase = SHU1_PREHEAT_IDLE; st->preheat_hold_start_ms = 0;
    st->dryout_running = false; st->dryout_end_ms = 0;
    st->health_test_running = false; st->health_test_phase = SHU1_HEALTH_IDLE;
    st->scheduled_preheat_enabled = false; st->scheduled_preheat_start_ms = 0;
    st->keep_warm_active = false; st->keep_warm_end_ms = 0;
    st->pickup_active = false;
    st->tempering_phase = SHU1_TEMPERING_IDLE;
    st->tempering_start_ms = 0; st->tempering_end_ms = 0;
    st->heat_soak_phase = SHU1_HEAT_SOAK_IDLE;
    st->session_started_ms = 0;
}

void shu1_virtual_door_ack(int64_t detected_ms) {
    shu1_settings_t st = shu1_state_get_settings();
    if (detected_ms > 0 && st.virtual_door_detected_ms == detected_ms && st.virtual_door_open_pending) {
        st.virtual_door_open_pending = false;
        shu1_state_update_settings(&st); // under policy guard, no change to job or authorization
    }
}

// Short, field-specific updates. A panel event must never restore stale GPIO or sensor data.
void shu1_state_outputs(bool heater, bool fan, bool update_fan) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    g_state.runtime.heater_output_on = heater;
    if (update_fan) g_state.runtime.fan_output_on = fan;
    xSemaphoreGive(g_state_mutex);
}

void shu1_panel_button(int id) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    g_state.runtime.physical_last_button = id;
    g_state.runtime.physical_last_button_ms = esp_timer_get_time()/1000;
    xSemaphoreGive(g_state_mutex);
}

void shu1_panel_notify(int level, const char *code, const char *message) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    shu1_runtime_t *r = &g_state.runtime;
    r->notification_level = level;
    snprintf(r->notification_code, sizeof(r->notification_code), "%s", code);
    snprintf(r->notification_message, sizeof(r->notification_message), "%s", message);
    r->notification_ms = esp_timer_get_time()/1000;
    xSemaphoreGive(g_state_mutex);
}

shu1_panel_status_t shu1_panel_status(void) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const shu1_settings_t *s = &g_state.settings;
    shu1_panel_status_t view = {
        .active = s->work_on || s->preheat_running || s->drying_running || s->dryout_running ||
                  s->health_test_running || s->keep_warm_active || s->pickup_active,
        .pending = s->scheduled_preheat_enabled || s->user_paused,
        .mode = s->work_mode, .fan = g_state.runtime.fan_output_on,
        .notification = g_state.runtime.notification_level, .fault = g_state.runtime.heater_fault
    };
    xSemaphoreGive(g_state_mutex);
    return view;
}

void shu1_state_init(void) {
    g_policy_mutex = xSemaphoreCreateMutex();
    g_state_mutex = xSemaphoreCreateMutex();
    configASSERT(g_policy_mutex && g_state_mutex);
    memset(&g_state, 0, sizeof(g_state));
    g_state.settings.work_on = false;
    g_state.settings.work_mode = SHU1_MODE_AUTO;
    g_state.settings.drying_mode = SHU1_DRYING_PLA;
    g_state.settings.target_temp_c = CONFIG_SHU1_TARGET_TEMP_C;
    g_state.settings.filter_trigger_bed_c = CONFIG_SHU1_FILTER_TRIGGER_BED_C;
    g_state.settings.heater_trigger_bed_c = CONFIG_SHU1_HEATER_TRIGGER_BED_C;
    g_state.settings.custom_temp_c = 50;
    g_state.settings.custom_timer_h = 12;
    g_state.settings.ptc_cutoff_c = CONFIG_SHU1_PTC_CUTOFF_C;
    g_state.settings.preheat_running = false;
    g_state.settings.preheat_target_temp_c = CONFIG_SHU1_TARGET_TEMP_C;
    g_state.settings.preheat_hold_min = 15;
    g_state.settings.preheat_phase = SHU1_PREHEAT_IDLE;
    g_state.settings.preheat_hold_start_ms = 0;
    g_state.settings.preheat_end_ms = 0;
    g_state.settings.preheat_complete_pending = false;
    g_state.settings.material_profile = SHU1_PROFILE_CUSTOM;
    g_state.settings.manual_session_max_min = SHU1_DEFAULT_MAX_SESSION_MIN;
    g_state.settings.session_started_ms = 0;
    g_state.settings.session_timeout_pending = false;
    g_state.settings.fan_postrun_min = SHU1_DEFAULT_FAN_POSTRUN_MIN;
    g_state.settings.cool_release_c = 40;
    g_state.settings.tempering_enabled = SHU1_DEFAULT_TEMPERING_ENABLED;
    g_state.settings.tempering_end_temp_c = SHU1_DEFAULT_TEMPERING_END_TEMP_C;
    g_state.settings.tempering_duration_min = SHU1_DEFAULT_TEMPERING_DURATION_MIN;
    g_state.settings.tempering_phase = SHU1_TEMPERING_IDLE;
    g_state.settings.tempering_start_temp_c = 0;
    g_state.settings.tempering_current_target_c = 0;
    g_state.settings.tempering_start_ms = 0;
    g_state.settings.tempering_end_ms = 0;
    g_state.settings.tempering_complete_pending = false;
    // Default is warning-only, not automatic profile switching.
    // This avoids silently changing an ASA chamber profile when U1 reports PLA, etc.
    g_state.settings.auto_material_profile_enabled = false;
    g_state.settings.material_mismatch_warning_enabled = SHU1_DEFAULT_MATERIAL_MISMATCH_WARNING_ENABLED;
    g_state.settings.material_mismatch_pending = false;
    g_state.settings.material_mismatch_user_profile = SHU1_PROFILE_CUSTOM;
    g_state.settings.material_mismatch_printer_profile = SHU1_PROFILE_CUSTOM;
    g_state.settings.material_mismatch_detected_ms = 0;
    g_state.settings.pause_hold_enabled = true;
    g_state.settings.pause_hold_strategy = SHU1_PAUSE_HOLD_KEEP;
    g_state.settings.pause_hold_min = 60;
    g_state.settings.pause_lower_after_min = 30;
    g_state.settings.pause_lower_by_c = 5;
    g_state.settings.pause_stop_after_min = 180;
    g_state.settings.pause_seen_start_ms = 0;
    g_state.settings.dryout_running = false;
    g_state.settings.dryout_target_temp_c = SHU1_DRYOUT_DEFAULT_TEMP_C;
    g_state.settings.dryout_duration_min = SHU1_DRYOUT_DEFAULT_MIN;
    g_state.settings.dryout_end_ms = 0;
    g_state.settings.dryout_complete_pending = false;
    g_state.settings.scheduled_preheat_enabled = false;
    g_state.settings.scheduled_preheat_delay_min = 0;
    g_state.settings.scheduled_preheat_target_c = CONFIG_SHU1_TARGET_TEMP_C;
    g_state.settings.scheduled_preheat_hold_min = 15;
    g_state.settings.scheduled_preheat_start_ms = 0;
    g_state.settings.scheduled_preheat_started_pending = false;
    g_state.settings.finish_conditioning_mode = SHU1_FINISH_NORMAL_COOLDOWN;
    g_state.settings.keep_warm_temp_c = SHU1_KEEP_WARM_DEFAULT_TEMP_C;
    g_state.settings.keep_warm_max_min = 60;
    g_state.settings.keep_warm_end_ms = 0;
    g_state.settings.keep_warm_active = false;
    g_state.settings.door_sensor_enabled = false;
    g_state.settings.door_open = false;
    g_state.settings.door_open_pending = false;
    g_state.settings.virtual_door_detection_enabled = SHU1_VDOOR_DEFAULT_ENABLED;
    g_state.settings.virtual_door_window_sec = SHU1_VDOOR_DEFAULT_WINDOW_SEC;
    g_state.settings.virtual_door_drop_c = SHU1_VDOOR_DEFAULT_DROP_C;
    g_state.settings.virtual_door_rate_c_per_min = SHU1_VDOOR_DEFAULT_RATE_C_PER_MIN;
    g_state.settings.virtual_door_min_base_temp_c = SHU1_VDOOR_DEFAULT_MIN_BASE_TEMP_C;
    g_state.settings.virtual_door_action = SHU1_VDOOR_DEFAULT_ACTION;
    g_state.settings.virtual_door_open = false;
    g_state.settings.virtual_door_open_pending = false;
    g_state.settings.virtual_door_detected_ms = 0;
    g_state.settings.virtual_door_window_start_ms = 0;
    g_state.settings.virtual_door_window_start_temp_c = NAN;
    g_state.settings.virtual_door_last_drop_c = 0.0f;
    g_state.settings.virtual_door_last_rate_c_per_min = 0.0f;
    g_state.settings.warmup_prediction_enabled = true;
    g_state.settings.heat_soak_enabled = false;
    g_state.settings.heat_soak_min = SHU1_DEFAULT_HEAT_SOAK_MIN;
    g_state.settings.heat_soak_band_c = SHU1_DEFAULT_HEAT_SOAK_BAND_C;
    g_state.settings.heat_soak_phase = SHU1_HEAT_SOAK_IDLE;
    g_state.settings.heat_soak_start_ms = 0;
    g_state.settings.heat_soak_end_ms = 0;
    g_state.settings.heat_soak_complete_pending = false;
    g_state.settings.chamber_stability_lock_enabled = false;
    g_state.settings.stability_lock_band_c = SHU1_DEFAULT_HEAT_SOAK_BAND_C;
    g_state.settings.stability_lock_min = SHU1_DEFAULT_STABILITY_LOCK_MIN;
    g_state.settings.filter_life_counter_enabled = true;
    g_state.settings.filter_life_limit_h = SHU1_DEFAULT_FILTER_LIFE_H;
    g_state.settings.filter_life_warning_pending = false;
    g_state.settings.heater_wear_tracking_enabled = true;
    g_state.settings.heater_wear_warning_pct = SHU1_DEFAULT_HEATER_WEAR_WARN_PCT;
    g_state.settings.heater_wear_warning_pending = false;
    g_state.settings.airflow_detection_enabled = SHU1_AIRFLOW_DEFAULT_ENABLED;
    g_state.settings.airflow_warning_pending = false;
    g_state.settings.pla_protection_enabled = true;
    g_state.settings.pla_protection_confirmed = false;
    g_state.settings.pla_protection_pending = false;
    g_state.settings.post_print_pickup_mode = SHU1_PICKUP_OFF;
    g_state.settings.pickup_keep_warm_min = 60;
    g_state.settings.pickup_active = false;
    g_state.settings.pickup_pending = false;
    g_state.settings.print_risk_enabled = true;
    g_state.settings.print_risk_score = 0;
    g_state.settings.print_risk_warning_pending = false;
    g_state.settings.start_print_warning_enabled = true;
    g_state.settings.start_print_warning_pending = false;
    g_state.settings.safety_score_enabled = true;
    g_state.settings.safety_score = 0;
    g_state.settings.setup_validation_passed = false;
    g_state.settings.setup_warning_pending = true;
    g_state.settings.first_setup_wizard_enabled = true;
    g_state.settings.first_setup_step = SHU1_SETUP_STEP_BLE_CONNECTED;
    g_state.settings.first_setup_complete = false;
    g_state.settings.temp_history_enabled = true;
    g_state.settings.history_sample_period_sec = SHU1_DEFAULT_HISTORY_SAMPLE_SEC;
    g_state.settings.incident_report_enabled = true;
    g_state.settings.incident_report_pending = false;
    g_state.settings.incident_report_seq = 0;
    strcpy(g_state.settings.incident_last_reason, "none");
    g_state.settings.output_safety_latch_enabled = SHU1_DEFAULT_OUTPUT_LATCH_ENABLED;
    g_state.settings.output_safety_latch_armed = false;
    g_state.settings.heater_output_verified = false;
    g_state.settings.fan_output_verified = false;
    g_state.settings.sensors_verified = false;
    g_state.settings.moonraker_verified = false;
    g_state.settings.notification_min_level = SHU1_NOTIFY_INFO;
    g_state.settings.language_code = SHU1_LANG_EN;
    g_state.settings.local_only_mode = SHU1_DEFAULT_LOCAL_ONLY_MODE;
    g_state.settings.ota_enabled = false;
    g_state.settings.ota_rollback_placeholder_enabled = false;
    g_state.settings.ota_status = SHU1_OTA_IDLE;
    g_state.settings.symbiont_mode_enabled = false;
    g_state.settings.symbiont_ventilation_allowed = false;
    g_state.settings.symbiont_safe_control_enabled = false;
    g_state.settings.symbiont_policy = SHU1_SYMBIONT_POLICY_READ_ONLY;
    g_state.settings.symbiont_notification_pending = false;

    g_state.settings.health_test_running = false;
    g_state.settings.health_test_phase = SHU1_HEALTH_IDLE;
    g_state.settings.health_test_target_c = SHU1_HEALTH_TEST_MAX_TARGET_C;
    g_state.settings.health_test_duration_sec = SHU1_HEALTH_TEST_DEFAULT_SEC;
    g_state.settings.health_test_result = SHU1_HEALTH_RESULT_NONE;
    g_state.settings.health_test_start_ms = 0;
    g_state.settings.health_test_start_ptc_c = NAN;
    g_state.settings.health_test_start_chamber_c = NAN;
    g_state.settings.health_test_complete_pending = false;
    g_state.runtime.chamber_temp_c = NAN;
    g_state.runtime.ptc_temp_c = NAN;
    g_state.runtime.chamber_instant_temp_c = NAN;
    g_state.runtime.ptc_instant_temp_c = NAN;
    g_state.runtime.stability_min_c = NAN;
    g_state.runtime.stability_max_c = NAN;
    g_state.runtime.warmup_eta_sec = -1;
    g_state.runtime.warmup_rate_c_per_min = 0.0f;
    g_state.runtime.heat_soak_remaining_sec = 0;
    g_state.runtime.heat_soak_ready = false;
    g_state.runtime.fan_on_accum_ms = 0;
    g_state.runtime.filter_life_pct = 0;
    g_state.runtime.last_health_ptc_rise_c = 0.0f;
    g_state.runtime.last_health_chamber_rise_c = 0.0f;
    g_state.runtime.heater_health_baseline_ptc_rise_c = 0.0f;
    g_state.runtime.heater_wear_pct = 0;
    g_state.runtime.airflow_score_pct = 100;
    g_state.runtime.airflow_warning_pending = false;
    g_state.runtime.print_risk_score = 0;
    g_state.runtime.print_risk_warning_pending = false;
    strcpy(g_state.runtime.print_risk_message, "No print risk score yet");
    g_state.runtime.start_print_warning_pending = false;
    g_state.runtime.safety_score = 0;
    g_state.runtime.setup_validation_passed = false;
    strcpy(g_state.runtime.safety_message, "Setup validation not completed");
    g_state.runtime.notification_level = SHU1_NOTIFY_INFO;
    strcpy(g_state.runtime.notification_code, "boot");
    strcpy(g_state.runtime.notification_message, "SnapHeater U1 booted");
    g_state.runtime.notification_ms = 0;
    g_state.runtime.incident_report_seq = 0;
    strcpy(g_state.runtime.incident_summary, "No incident report captured");
    g_state.runtime.output_safety_latch_ready = false;
    strcpy(g_state.runtime.symbiont_status, "U1 Symbiont Mode disabled; Moonraker read-only observation active");
    g_state.runtime.zero_cross_edges = 0;
    g_state.runtime.zero_cross_edges_per_sec = 0;
    g_state.runtime.zero_cross_last_period_us = 0;
    g_state.runtime.zero_cross_min_period_us = 0;
    g_state.runtime.zero_cross_max_period_us = 0;
    g_state.runtime.zero_cross_last_edge_ms = 0;
    g_state.runtime.zero_cross_signal_present = false;

    strcpy(g_state.runtime.material_advice, "No material advice yet");
    strcpy(g_state.runtime.material_mismatch_message, "No material/profile mismatch");
    g_state.runtime.physical_last_button = SHU1_PHYS_BTN_NONE;
    g_state.runtime.physical_last_button_ms = 0;
    strcpy(g_state.runtime.physical_panel_status, "Physical panel ready; button/LED GPIOs may be disabled until verified");
    g_state.runtime.chamber_sensor_status = SHU1_SENSOR_INVALID;
    g_state.runtime.ptc_sensor_status = SHU1_SENSOR_INVALID;
    g_state.runtime.heater_fault = CONFIG_SHU1_ENABLE_HEATER_OUTPUT ? SHU1_HEATER_OK : SHU1_HEATER_DISABLED_BY_BUILD;
    strcpy(g_state.printer.webhooks_state, "unknown");
    strcpy(g_state.printer.print_state, "standby");
    strcpy(g_state.printer.normalized_state, "idle");
    strcpy(g_state.printer.filename, "");
    strcpy(g_state.printer.active_tool_object, "extruder");
    strcpy(g_state.printer.active_material, "-");
    strcpy(g_state.printer.active_color_rgba, "#FFFFFFFF");
    strcpy(g_state.printer.u1_chamber_object, "temperature_sensor cavity");
    strcpy(g_state.printer.cavity_fan_object, "");
    g_state.printer.active_tool = 0;
    g_state.printer.active_tool_temp = NAN;
    g_state.printer.u1_chamber_temp = NAN;
    g_state.printer.cavity_fan_speed = NAN;
}

SemaphoreHandle_t shu1_state_mutex(void) { return g_state_mutex; }

void shu1_state_get(shu1_state_t *out) {
    if (!out) return;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    *out = g_state;
    xSemaphoreGive(g_state_mutex);
}

shu1_settings_t shu1_state_get_settings(void) {
    shu1_settings_t v;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    v = g_state.settings;
    xSemaphoreGive(g_state_mutex);
    return v;
}

shu1_runtime_t shu1_state_get_runtime(void) {
    shu1_runtime_t v;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    v = g_state.runtime;
    xSemaphoreGive(g_state_mutex);
    return v;
}

shu1_printer_state_t shu1_state_get_printer(void) {
    shu1_printer_state_t v;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    v = g_state.printer;
    xSemaphoreGive(g_state_mutex);
    return v;
}

void shu1_settings_limit_targets(shu1_settings_t *s) {
    if (!s) return;
    int maximum = CONFIG_SHU1_MAX_TARGET_TEMP_C < SHU1_VALIDATION_MAX_TARGET_C
        ? CONFIG_SHU1_MAX_TARGET_TEMP_C : SHU1_VALIDATION_MAX_TARGET_C;
    if (s->target_temp_c > maximum) s->target_temp_c = maximum;
    if (s->target_temp_c < 0) s->target_temp_c = 0;
    if (s->custom_temp_c > maximum) s->custom_temp_c = maximum;
    if (s->custom_temp_c < 0) s->custom_temp_c = 0;
    if (s->preheat_target_temp_c > maximum) s->preheat_target_temp_c = maximum;
    if (s->preheat_target_temp_c < 0) s->preheat_target_temp_c = 0;
    if (s->scheduled_preheat_target_c > maximum) s->scheduled_preheat_target_c = maximum;
    if (s->scheduled_preheat_target_c < 0) s->scheduled_preheat_target_c = 0;
    if (s->dryout_target_temp_c > maximum) s->dryout_target_temp_c = maximum;
    if (s->dryout_target_temp_c < 0) s->dryout_target_temp_c = 0;
    if (s->health_test_target_c > maximum) s->health_test_target_c = maximum;
    if (s->health_test_target_c < 0) s->health_test_target_c = 0;
    if (s->tempering_end_temp_c > maximum) s->tempering_end_temp_c = maximum;
    if (s->tempering_end_temp_c < 0) s->tempering_end_temp_c = 0;
    if (s->tempering_current_target_c > maximum) s->tempering_current_target_c = maximum;
    if (s->tempering_current_target_c < 0) s->tempering_current_target_c = 0;
    if (s->keep_warm_temp_c > maximum) s->keep_warm_temp_c = maximum;
    if (s->keep_warm_temp_c < 0) s->keep_warm_temp_c = 0;
}

void shu1_state_update_settings(const shu1_settings_t *settings) {
    if (!settings) return;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    g_state.settings = *settings;
    shu1_settings_limit_targets(&g_state.settings);
    xSemaphoreGive(g_state_mutex);
}

void shu1_state_update_settings_command(const shu1_settings_t *settings) {
    if (!settings) return;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const uint32_t prev_job = g_state.settings.job_id;
    const bool previously_on = g_state.settings.work_on;
    g_state.settings = *settings;
    shu1_settings_limit_targets(&g_state.settings);
    if (!settings->work_on ||
        settings->job_id != prev_job || !previously_on) {
        g_state.settings.printer_invalidations = g_state.printer.invalidations;
        if (!settings->work_on) g_state.settings.fluid_job = false;
    }
    ++g_command_epoch;
    if (g_command_epoch == 0) ++g_command_epoch;
    xSemaphoreGive(g_state_mutex);
}

uint32_t shu1_state_command_epoch(void) {
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    uint32_t value = g_command_epoch;
    xSemaphoreGive(g_state_mutex);
    return value;
}

bool shu1_state_commit_control_if_epoch(const shu1_settings_t *settings,
                                        const shu1_runtime_t *runtime,
                                        uint32_t expected_epoch) {
    if (!settings || !runtime) return false;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const bool current = g_command_epoch == expected_epoch;
    if (current) {
        g_state.settings = *settings;
        shu1_settings_limit_targets(&g_state.settings);
        g_state.runtime = *runtime;
    }
    xSemaphoreGive(g_state_mutex);
    return current;
}

void shu1_state_update_runtime(const shu1_runtime_t *runtime) {
    if (!runtime) return;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    g_state.runtime = *runtime;
    xSemaphoreGive(g_state_mutex);
}

void shu1_state_update_printer(const shu1_printer_state_t *printer) {
    if (!printer) return;
    xSemaphoreTake(g_state_mutex, portMAX_DELAY);
    const shu1_printer_state_t *old = &g_state.printer;
    const bool active = !strcmp(old->normalized_state,"printing") || !strcmp(old->normalized_state,"paused");
    const bool ongoing = !strcmp(printer->normalized_state,"printing") || !strcmp(printer->normalized_state,"paused");
    const bool terminal = strcmp(printer->normalized_state,"idle") && !ongoing &&
                          strcmp(printer->normalized_state,"complete");
    const bool lost = !printer->moonraker_connected || !printer->klippy_ready ||
                      !printer->subscribed || strcmp(printer->webhooks_state,"ready");
    const bool replaced = (active && !strcmp(printer->normalized_state,"idle")) ||
        (!strcmp(old->normalized_state,"complete") && ongoing) ||
        (active && old->filename[0] && printer->filename[0] && strcmp(old->filename,printer->filename)) ||
        (active && ongoing && old->total_duration_sec > printer->total_duration_sec + 1.0f);
    uint32_t generation = old->invalidations + (terminal || lost || replaced);
    g_state.printer = *printer;
    g_state.printer.invalidations = generation;
    // Only a complete Moonraker control snapshot renews validity.
    xSemaphoreGive(g_state_mutex);
}

const char *shu1_sensor_status_str(shu1_sensor_status_t status) {
    switch (status) {
    case SHU1_SENSOR_OK: return "ok";
    case SHU1_SENSOR_SHORT: return "short";
    case SHU1_SENSOR_OPEN: return "open";
    case SHU1_SENSOR_INVALID: return "invalid";
    default: return "unknown";
    }
}

const char *shu1_heater_fault_str(shu1_heater_fault_t fault) {
    switch (fault) {
    case SHU1_HEATER_OK: return "ok";
    case SHU1_HEATER_SENSOR_FAULT: return "sensor_fault";
    case SHU1_HEATER_OVERTEMP: return "overtemp";
    case SHU1_HEATER_NO_RISE: return "no_temperature_rise";
    case SHU1_HEATER_DISABLED_BY_BUILD: return "disabled_by_build";
    case SHU1_HEATER_DISABLED_BY_PROBE_LOCK: return "probe_api_disabled";
    case SHU1_HEATER_DRYING_TIMER_EXPIRED: return "drying_timer_expired";
    case SHU1_HEATER_PRINTER_NOT_READY: return "printer_not_ready";
    case SHU1_HEATER_PREHEAT_COMPLETE: return "preheat_complete";
    case SHU1_HEATER_SESSION_TIMEOUT: return "session_timeout";
    case SHU1_HEATER_DRYOUT_COMPLETE: return "dryout_complete";
    case SHU1_HEATER_HEALTH_TEST_COMPLETE: return "health_test_complete";
    case SHU1_HEATER_HEALTH_TEST_FAILED: return "health_test_failed";
    case SHU1_HEATER_DOOR_OPEN: return "door_open";
    case SHU1_HEATER_PERSISTED_FAULT: return "persisted_fault";
    case SHU1_HEATER_NVS_UNREADABLE: return "fault_store_unreadable";
    case SHU1_HEATER_PANIC_OFF: return "panic_off";
    case SHU1_HEATER_LINK_LOST: return "controller_link_lost";
    case SHU1_HEATER_ZERO_CROSS_LOST: return "zero_cross_lost";
    default: return "unknown";
    }
}
