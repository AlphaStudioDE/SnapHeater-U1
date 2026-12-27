"""Run the complete production safety loop and actuator logic with offline I/O."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
SCENARIOS=("chamber_open", "ptc_short", "nan_with_ok_status", "adc_read_error",
           "instant_ptc_overheat", "instant_chamber_overheat", "zero_cross_loss",
           "foldback_33k", "foldback_82k", "frozen_cold_sensors", "ineffective_cooling",
           "overheat_and_nvs_failure", "off", "watchdog_registration_failure",
           "hot_reboot_cooldown", "ota_maintenance", "stalled_task_and_reboot_observation",
           "dual_raw_freeze_near_target_and_recovery", "rest_disconnect_keeps_local_job", "ble_disconnect_keeps_local_job",
           "ota_rejected_while_heating", "zero_cross_return_stays_disarmed",
           "zero_cross_clear_and_explicit_rearm", "zero_cross_nvs_failure",
           "startup_without_zero_cross", "zero_cross_loss_after_off",
           "zero_cross_loss_while_ssr_off", "zero_cross_gap_between_ticks",
           "zero_cross_stale_clear_cannot_clear_new_fault",
           "normal_work_request_without_manual_arm", "idle_does_not_auto_start",
           "automatic_session_zc_return_stays_off", "automatic_session_sensor_fault",
           "auto_tempering_finish_and_ramp", "auto_normal_finish_without_tempering",
           "auto_stale_completion_does_not_start_tempering", "auto_tempering_never_ramps_up",
           "offline_phone_print_completes_and_tempers", "offline_phone_off_still_wins",
           "offline_phone_zc_loss_stays_off", "offline_phone_sensor_fault",
           "offline_phone_drying_deadline", "offline_phone_scheduled_preheat",
           "user_pause_blocks_ssr", "off_clears_paused_job", "sensor_fault_clears_paused_job",
           "replayed_adc_sequence", "old_adc_timestamp", "future_adc_timestamp", "slow_adc_acquisition",
           "freeze_warning_resolves", "freeze_warning_user_stop", "freeze_warning_sensor_fault_immediate",
           "freeze_warning_zc_loss_immediate", "freeze_warning_overheat_immediate", "freeze_warning_pause_does_not_extend_deadline",
           "symbiont_curve_no_simultaneous_heating", "symbiont_overheat_still_latches", "symbiont_disconnect_does_not_stop_manual_job",
           "negative_ptc_offset_cannot_delay_cut", "negative_chamber_offset_cannot_delay_cut",
           "foldback_override_cannot_raise_board_limit", "chamber_only_freeze_continuous_on",
           "ptc_only_freeze_continuous_on", "dual_freeze_partial_recovery_keeps_deadline",
           "bangbang_boundaries_and_off", "airflow_advisory_survives_foldback_cycles",
           "fluid_lease_expires_without_network_worker",
           "auto_cancel_no_restart","klipper_shutdown_no_restart","pause_hold_disabled",
           "ack_then_complete","complete_control","purge_instant_leads_average","rebound_after_release",
           "fluid_preference_prevents_takeover","fluid_owner_change_stops","inconsistent_drying_target",
           "cancel_and_reconnect_between_ticks","true_pause_hold","complete_then_ack",
           "ota_negative_offset","invalid_samples_fail_diagnostics","reject_50ms_zc",
           "zc_cadence_loss_latches","pla_warning_edges","valid_60hz",
           "auto_replaced_filename","auto_replaced_duration","complete_off_then_ack",
           "new_print_during_tempering","new_print_same_tick_as_ack","auto_error",
           "pause_lower_two_episodes","dry_40","dry_55","dry_mismatched_preset")

class ControlLoopSimulationTests(unittest.TestCase):
    def test_production_control_loop_scenarios(self):
        idf=Path(os.environ["IDF_PATH"])
        with tempfile.TemporaryDirectory(prefix="shu1-loop-sim-") as temp:
            exe=Path(temp)/"control_loop.exe"
            cmd=[os.environ.get("CC","clang"),"-std=c11","-D_CRT_SECURE_NO_WARNINGS",
                 "-DESP_ERROR_CHECK(x)=assert((x)==0)"]
            for p in [ROOT/"tests/loop_stubs",ROOT/"tests/safety_stubs",ROOT/"tests/stubs",
                      ROOT/"main",Path(os.environ.get("SHU1_TEST_CONFIG", str(ROOT/"build-heater-compile-test/config"))),idf/"components/json/cJSON"]:
                cmd.append("-I"+str(p))
            for p in ["tests/control_loop_sim.c","main/app_state.c","main/control_lease.c",
                      "main/safety_latch.c","main/session_journal.c","main/heater.c","main/fan_triac.c","main/profiles.c"]:
                cmd.append(str(ROOT/p))
            if os.name!="nt": cmd.extend(["-D_DEFAULT_SOURCE","-include","strings.h","-lm","-pthread"])
            result=subprocess.run(cmd+["-o",str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            for index,name in enumerate(SCENARIOS):
                with self.subTest(scenario=name):
                    result=subprocess.run([str(exe),str(index)],capture_output=True,text=True,timeout=15)
                    self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                    print(name+": "+result.stdout.strip())

if __name__=="__main__": unittest.main()
