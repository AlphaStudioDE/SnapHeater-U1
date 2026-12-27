> **Archive.** This note describes an earlier revision. For 1.0.2 use the [current documentation](README.md), [control contract](APP_CONTROL_CONTRACT.md) and [installation guide](INSTALL_1.0.2.md).

# SnapHeater U1 BLE / Android control

> 2026-09-06: Anti-Warp, Large Print Protection, Safe Overnight, recipes and
> Showcase metadata and legacy Smart Resume have been retired. Their descriptions/payload examples below
> are historical, not supported controls. See [Current implementation](CURRENT_IMPLEMENTATION.md)
> and [pause/history update](LOCAL_HISTORY_PAUSE_UPDATE.md) for current behavior.

Version: 0.4.0-dev

### Safety contract update — 2026-09-05

REST, BLE and physical control remain available through the common arbiter.
An initial REST token can be provisioned after unlocking the current BLE session
with its configured PIN: send a separate `{"rest_token":"<16–64 characters>"}`
write. No additional fields are accepted. The device must be cold/idle under the
same maintenance rules as OTA/reset. Use a random token, not the example text.
This low-level command is available in firmware; no new Android provisioning UI
was added by the firmware fixes.

Factory reset now requires a dedicated
`{"factory_reset":"factory-reset","expected_revision":13}` request using the
current revision. It is rejected when hot, busy, sensor data is stale/invalid,
or a fault is latched. The physical gesture uses the same procedure.

Temperature values may be JSON `null` on a sensor fault; inspect the explicit
`chamber_sensor_status` and `ptc_sensor_status` fields. Strings are JSON-escaped.
If a status exceeds the negotiated ATT notification size, the notification is
`{"read":true}`: obtain the complete value with a GATT read. The existing Android
client polls through reads. Do not parse the hint as a full status snapshot.

This firmware adds a local Bluetooth Low Energy control layer for an Android app.
BLE is intended for near-field control, emergency access and later Wi-Fi provisioning.
Normal Snapmaker U1 synchronization still uses Wi-Fi + Moonraker.

> Archived custom-firmware BLE contract. The active app direction is discovering
> The active target is SnapHeater firmware on original Panda Breath electronics,
> with firmware safety interlocks authoritative over Android requests.

## BLE role

SnapHeater U1 acts as a BLE peripheral and advertises as:

```txt
SnapHeater U1
```

The advertised name is configurable in `idf.py menuconfig`:

```txt
SnapHeater U1 -> BLE / Android control -> BLE advertised device name
```

## Safety model

BLE reads are allowed without unlock:

- status read,
- diagnostics read,
- status notifications.

Control writes are locked by default. The app must first write:

```json
{"unlock":"123456"}
```

Change the development PIN before real use:

```txt
CONFIG_SHU1_BLE_CONTROL_PIN
```

This is an application-level lock for development. A production Android app should also use BLE pairing/bonding or an app-specific provisioning flow.

The normal heater output is still blocked in research builds unless this is explicitly enabled for DIY/research hardware:

```txt
CONFIG_SHU1_ENABLE_HEATER_OUTPUT=y
```

So BLE can change desired settings, but it cannot energize the physical heater when the build-level heater lock is disabled.

BLE is one available control transport, not a permanent exclusive controller.
The first BLE start claims the active heat session and returns its lease in the
status `control` object. Later BLE mutations carry `lease_id` and
`expected_revision`; Android renews that exact lease with a `heartbeat` write.
REST remains readable and can always stop the device. An explicit
`"takeover":true` switches ownership only after firmware forces heater output
off; a new lease is then issued to the new transport. Physical buttons always
retain local stop/takeover authority. Moonraker is AUTO telemetry, not a direct
settings writer.

Phone disconnection does not cancel an accepted local job. At command-lease
expiry, ownership becomes `local_job`; old tokens become invalid. Android
recovers an expired heartbeat through a read-only status fetch, not by replaying
a heating command. Panda connects to Moonraker directly over its own Wi-Fi.

## GATT service

Private service UUID:

```txt
01103155-4853-4291-7c4a-5ba100001011
```

Characteristics:

| Purpose | UUID | Properties |
|---|---|---|
| Status | `01103155-4853-4291-7c4a-5ba101001011` | Read + Notify |
| Control | `01103155-4853-4291-7c4a-5ba102001011` | Write + Write Without Response |
| Diagnostics | `01103155-4853-4291-7c4a-5ba103001011` | Read |

Note: NimBLE stores 128-bit UUIDs internally in little-endian order. Use the displayed UUIDs in Android tools only after verifying them with a scanner such as nRF Connect, because some apps display vendor UUIDs byte-reordered.

## Status characteristic

Short JSON designed for notifications:

```json
{
  "v":"0.4.0-dev",
  "on":true,
  "m":4,
  "set":60,
  "tc":60.1,
  "tp":96.0,
  "h":false,
  "f":true,
  "err":"ok",
  "dry":false,
  "rem":0,
  "ph":2,
  "pr":1720,
  "pd":false
}
```

Fields:

| Field | Meaning |
|---|---|
| `v` | firmware version |
| `on` | work_on setting |
| `m` | mode: 1 auto, 2 power/manual, 3 drying, 4 preheat/hold |
| `set` | chamber target temperature |
| `dry` | drying timer running |
| `rem` | drying remaining seconds |
| `tc` | chamber temperature |
| `tp` | PTC local temperature |
| `h` | physical heater output state |
| `f` | fan output state |
| `err` | heater/safety fault |
| `ph` | preheat phase: 0 idle, 1 heating, 2 holding, 3 complete |
| `pr` | preheat remaining seconds during hold |
| `pd` | preheat done pending; Android should show local notification |

The current compact status also contains:

```json
{"control":{"owner":"ble","state_revision":13,"lease_active":true,"lease_remaining_ms":298000,"lease_id":"<32 hex>"}}
```

`lease_id` is exposed over BLE only to the unlocked BLE session that currently
owns control. Other clients can observe owner/revision but cannot retrieve and
reuse that lease.

## Control characteristic

Unlock first:

```json
{"unlock":"123456"}
```

Set manual mode to 45 C:

```json
{"work_on":true,"work_mode":2,"set_temp":45}
```

Set auto mode:

```json
{"work_on":true,"work_mode":1,"set_temp":50,"filtertemp":30,"hotbedtemp":80}
```

Start PLA drying:

```json
{"filament_drying_mode":1,"isrunning":true}
```

Start custom drying at 50 C for 8 hours:

```json
{"filament_drying_mode":4,"custom_temp":50,"custom_timer":8,"isrunning":true}
```

Stop everything:

```json
{"work_on":false,"isrunning":false}
```

The firmware clamps unsafe values:

- `set_temp`: 0 to `CONFIG_SHU1_MAX_TARGET_TEMP_C`, default max 60 C,
- `custom_temp`: 40 to max target,
- `ptc_cutoff`: 60 to hard cutoff,
- `custom_timer`: 1 to 99 h.

## Android app minimum flow

1. Scan for BLE device name `SnapHeater U1`.
2. Connect.
3. Discover services.
4. Read Diagnostics once.
5. Subscribe to Status notifications.
6. Write unlock JSON.
7. Write control JSON.
8. Show live status from notifications.

## Suggested Android UI

Main screen:

- big status: Off / Auto / Manual / Drying / Error,
- chamber temperature,
- PTC temperature,
- target temperature slider, max 60 C,
- Auto / Manual / Drying buttons,
- ON/OFF switch,
- error banner,
- Moonraker state.

Drying screen:

- PLA 55 C / 12 h,
- PETG 60 C / 12 h,
- ABS 60 C / 12 h,
- Custom 40-60 C / 1-99 h.

Diagnostics screen:

- raw ADC chamber,
- raw ADC PTC,
- sensor status,
- heater fault,
- accepted hardware pin map,
- heater build lock state,
- firmware version.


## Preheat / Hold command

Start preheat to 60 C and hold the chamber for 30 minutes after target is reached:

```json
{"preheat_running":true,"preheat_target":60,"preheat_hold_min":30}
```

When the hold time expires, BLE status contains `pd=true`. The Android app should create a local phone notification and then acknowledge it:

```json
{"ack_preheat_complete":true}
```

See `docs/preheat_hold_android.md` for phase details.

## v0.5.0 BLE additions

The BLE Control characteristic also accepts:

```json
{"profile":"ASA"}
```

```json
{"material_profile":4}
```

```json
{"manual_session_max_min":120}
```

```json
{
  "wifi_ssid":"MyWiFi",
  "wifi_password":"secret",
  "moonraker_host":"192.168.1.100",
  "moonraker_port":7125
}
```

The compact BLE status notification now includes:

- `prof` / `prof_name` — selected material profile
- `sess_to` — session timeout pending; Android should show a local notification

Example:

```json
{"prof":2,"prof_name":"PETG","sess_to":false}
```

## v0.7 Android notification additions

Compact BLE status now includes:

```json
{
  "tmph": 1,
  "tmpt": 42,
  "tmpr": 1200,
  "tmpd": false
}
```

Where:

- `tmph` = tempering phase (`0` idle, `1` active, `2` complete),
- `tmps` = tempering start temperature,
- `tmpt` = current tempering target,
- `tmpe` = tempering end temperature (`0` means heater-off target),
- `tmpr` = remaining seconds,
- `tmpp` = tempering progress in percent,
- `tmpd` = tempering-complete pending notification.

The Android app should show a local notification when `tmpd=true`, then send:

```json
{"ack_tempering_complete":true}
```

The app may configure the policy with:

```json
{"tempering_enabled":true,"tempering_duration_min":30,"tempering_end_temp":0,"fan_postrun_min":5}
```


### Android UI rule for tempering duration

Tempering should not be a hidden firmware rule. In the Android app:

- show a **Tempering** checkbox in AUTO/print settings,
- when checked, open a duration picker,
- send the chosen duration to firmware,
- keep `tempering_end_temp=0` by default to mean "ramp to heater-off".

Recommended BLE control write:

```json
{"tempering_enabled":true,"tempering_duration_min":30,"tempering_end_temp":0}
```

If the user unchecks Tempering:

```json
{"tempering_enabled":false}
```

Compact BLE status includes:

```json
{"tmph":1,"tmps":60,"tmpt":42,"tmpe":0,"tmpr":1200,"tmpp":33,"tmpd":false}
```


## v1.1 Virtual Door / Open Lid Detection

SnapHeater can infer probable chamber/top-cover opening from a sudden chamber temperature drop in every mode, including printing, preheat, drying, manual heating, tempering and idle cooldown. This is advisory only: it never stops a job or sets a heater fault. Sensor, overtemperature and zero-cross protections remain independent.

Example command:

```json
{
  "virtual_door_detection_enabled": true,
  "virtual_door_window_sec": 60,
  "virtual_door_drop_c": 4,
  "virtual_door_rate_c_per_min": 4,
  "virtual_door_min_base_temp": 35,
  "virtual_door_action": 0
}
```

Action values:

- `0`: notify only,
- Legacy values `1` and `2` are normalized to notify-only, including saved settings.

Status fields include `virtual_door_open`, `virtual_door_open_pending`, `virtual_door_last_drop_c` and `virtual_door_last_rate_c_per_min`.

Android/local UI should show a notification when `virtual_door_open_pending=true`, then acknowledge with:

```json
{"virtual_door_ack": 61000}
```

Use the exact event timestamp from `virtual_door_detected_ms` (BLE: `vdoor_ms`) in this standalone authenticated/unlocked receipt. No control lease is required; an old receipt cannot clear a newer event. Compact BLE also includes `vdoor_enabled`, `vdoor`, `vdoor_pending` and `vdoor_drop`.

The Android app displays an alert and posts a system notification when allowed. Delivery requires receiving telemetry: there is no always-running background service. The latest unacknowledged event survives phone disconnection in Panda RAM, not Panda reboot; multiple events coalesce to the latest. Default thresholds remain a 4 °C drop over a 60-second window, at least 4 °C/min, with baseline at least 35 °C. A drop is not proof of an open door.

Legacy clients can clear the latched state with an ordinary authorized settings command:

```json
{"clear_virtual_door_open": true}
```

## v1.3 Android UI sections

The Android app should expose the following optional panels:

- Warm-up prediction and heat soak: `heat_soak_enabled`, `heat_soak_min`, `heat_soak_band_c`.
- Filter/service counters: `filter_life_counter_enabled`, `filter_life_limit_h`.
- PLA protection warning: `pla_protection_enabled`, `pla_protection_confirmed`.
- Airflow warning: `airflow_detection_enabled`.
- Print risk and start warning: `print_risk_enabled`, `start_print_warning_enabled`.
- Recipes: `local_recipes_enabled`, `active_recipe_slot`, `active_recipe_name`.
- Setup safety checklist: read `safety_score`, `setup_validation_passed`, `safety_message`.
# Activation without manual arming

Android submits the selected mode through the existing BLE command contract,
including its lease/heartbeat requirements. No separate arm action is required.
Firmware runtime gates remain authoritative. An idle `latch_ready=false`
does not prevent submitting a work request. Faults and maintenance still block
activation. Legacy disarm is unconditional OFF; legacy arm has no effect.
# Moonraker connection changes

The unlocked BLE settings path accepts the dedicated `printer_setup` command.
See [Moonraker setup](MOONRAKER_SETUP.md) for fields, progress, failure handling
and credential limitations. Use matching Android and firmware versions.
