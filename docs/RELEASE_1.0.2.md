# SnapHeater U1 1.0.2

**[Testing prerelease 1.0.2](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2)** · [Aktualizacja po polsku](UPDATE_1.0.2_PL.md)

**Before replacing the 1.0.1 app, verify that LAN control works for your Panda.** Update the app first and use LAN for the firmware update. BLE needs both ends on the new protocol.

This package has no hardware qualification. Read [Safety status](SAFETY_STATUS.md) and [Installation and recovery](INSTALL_1.0.2.md) before considering a device test.

## Five corrections to heater control

| Audit | What changed | Reproduce offline |
|---|---|---|
| P0.1 | Panel STOP and DRY use small state updates. OFF cuts the SSR command before logging or persistence. A worker handles BLE service commands outside the GATT callback. | `tools/check_stack.py` and `tests/safety_state_host_test.c` |
| P0.2 | Both sensors must be below the release threshold for five seconds, using instantaneous and averaged readings with conservative offsets. Reheating after release requests the fan again. | `purge_instant_leads_average` and `rebound_after_release` |
| P0.3 | AUTO separates cancellation, error, shutdown, data loss, pause and completion. A changed print cannot inherit an active task. The option to maintain temperature during printer pause now takes effect. | `auto_cancel_no_restart`, `klipper_shutdown_no_restart`, `pause_hold_disabled` and `auto_replaced_filename` |
| P0.4 | A FluidU1 job retains its origin and deadline. Preferences and warning acknowledgements cannot change ownership or renew heating. | `fluid_preference_prevents_takeover` and `fluid_owner_change_stops` |
| P0.5 | Drying accepts 40–55 °C. Both transports and the regulator reject inconsistent targets. Android distinguishes the effective target from the selection. | `dry_40`, `dry_55`, `dry_mismatched_preset` and `StatusContractTest` |

## Communication and recovery

- **P1.1** BLE sends a compact status, frozen pages and atomic writes with a 512-byte ceiling per attribute. STOP cancels a partial transfer. An uncertain start is never retried automatically.
- **P1.2** OTA requires stable cold readings and a fresh control loop. The app exposes the LAN update permission. Startup checks local services independently of Wi-Fi. Separate hardware test plans distinguish the new image from a return to the previous slot.
- **P1.3** Print completion and acknowledgements refer to a job ID. Only a completed print can start the AUTO tempering ramp.
- **P1.4** Heating requires a stable zero-cross cadence. The [fan notes](panda_breath_fan_triac.md) explain the proposed bounds and remaining measurements.
- **P1.5** Android verifies the full device ID, requires explicit OFF readback and preserves uncertainty after interruption. Routine reads keep the Bluetooth bond.
- **P1.6** Repeated PLA warnings are counted. The event buffer protects recent critical entries. The app marks gaps when receiving events.

## Operator experience and maintenance

The dashboard explains safety blocks and keeps OFF accessible. Diagnostics show actual device data. Temperature history uses 720 samples at ten-second intervals when enabled. Sensor identity suggestions remain advisory. FluidU1 uses the existing wire protocol. See [control contract](APP_CONTROL_CONTRACT.md) and [FluidU1 pairing](FLUID.md).

The regression set includes 126 host tests with 97 control-loop scenarios and 35 Android unit tests. The build checks selected stack paths, BLE message boundaries, Android payloads against the firmware, and the contents of the package. Physical tests run separately. No production signing or automatic download is provided.
