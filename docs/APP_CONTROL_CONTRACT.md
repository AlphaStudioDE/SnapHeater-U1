# Android and firmware control contract for 1.0.2

Use matching Android and firmware sources from this tree. Offline verification
is not physical qualification.

- REST and BLE use the same Kotlin job payload builder. Explicit work_on and
  work_mode replace an old job; OFF/emergency/disarm handling still runs first.
- Preheat sends preheat_running, preheat_target and preheat_hold_min.
- Drying requires equal set_temp and custom_temp in 40–55 °C. It sends isrunning and exact
  drying_duration_min. Existing global session limits remain authoritative.
- Standalone Tempering sends tempering_start_now with an explicit activation.
  It uses the manual controller without a printer, ramps from the selected
  target down to 35 C over the chosen duration, then stops. It never ramps
  upward when the starting target is below 35 C. This is not refrigeration.
- AUTO + Tempering still waits for printer completion.
- Advanced settings are configuration-only requests without start flags.
  Saving while OFF cannot request heating; saving during a job does not reset
  job timers. The editor keeps its draft separate from polling.
- Scheduling has separate confirm/cancel actions: delay 1–1440 minutes, target
  30–55 C and hold after reaching target 1–240 minutes. The app requires the
  current job to be stopped first. BLE status includes settings readback.

## LAN credentials

The app no longer uses token "web". While connected by BLE and with all jobs
stopped, advanced settings can provision a unique 16–64-character token using
the existing unlocked rest_token command. Retain a copy for another phone/IP.
Panda stores the token in NVS. Android stores its copy encrypted with an Android
Keystore AES-GCM key, associated with the Panda address.

GET /api/v2/auth validates X-DragonBreath-Auth without changing device state.
LAN connection setup verifies access before reporting success. A bad entered
token does not overwrite a previously saved valid credential. Token setup uses
the idle networking gate, not OTA's cold-temperature gate; it starts no outputs.
This does not add TLS or replace the development BLE PIN/bonding design. Use a
trusted LAN; Android key loss/restoration can require token re-entry.

## Device identity, revisions and STOP

A saved connection must match the full twelve-digit hexadecimal device ID. The short label on the device list is only for display. Android supplies `X-SnapHeater-Device` on LAN mutations. The server rejects a mismatch when supplied. Explicit work commands use a fresh `expected_revision`. A stale request requires another read and user decision.

Preference-only writes increment the revision without changing ownership or the job ID. A FluidU1 job retains its lease requirements. A door acknowledgement cannot erase the print completion edge. Never retry a start automatically after an uncertain response.

A direct `{"safe_stop":true}` supersedes an incomplete BLE transfer. A successful transport callback alone cannot confirm OFF. Read a complete status from the same device and verify explicit false values for `work_on` and `heater_output_on` with a valid revision. Cooling may continue. Treat missing fields, timeout and a lost connection as unconfirmed.

## BLE transfer format

Use matching 1.0.2 peers. The service UUID is `7b2f1000-4a6f-4c2d-9a1e-2f4f53485531`. Characteristic suffixes below replace the final four digits of the first group. The [Bluetooth ATT specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core_v7.0/out/en/host/attributeprotocol-att--specification.html) caps a value at 512 octets.

- `1001` returns a compact status with `device_id`, `revision`, `on`, `h`, `f` and `err`. Use full status for confirmation. `1002` accepts direct control including STOP.
- `1006` carries framed UTF-8 bytes. The eight-byte header contains `0xA1`, kind, nonzero transfer ID, byte offset and total byte count. The last three fields are little-endian 16-bit integers.
- Kind 0 assembles one command of up to 1,024 bytes. Each write including its header fits `min(MTU - 3, 512)`. Reject gaps, inconsistent IDs, lengths or totals. Dispatch only a complete command.
- Kinds 1, 3, 4 and 5 request status, diagnostics, history and events. Append a little-endian 32-bit history cursor (otherwise zero) to the header. Start at offset zero, total zero. Read the response, then request the next byte offset with the same ID, kind, cursor and returned total. Each read is limited to `min(MTU - 2, 512)`, header included. Decode only after collecting the entire snapshot.
- Restart reads at offset zero after an interrupted transfer. Never combine data from different snapshots. See `main/ble_frames.h` and Android `BleFrames.kt`.

## Tests

Run Android gradle testDebugUnitTest before Python unittest discovery. Kotlin
tests execute the real payload builders and export app/build/control-fixtures.
test_app_firmware_contract.py feeds these JSONs through both production parser
sections, checking mode replacement, AUTO, preheat, exact drying time, standalone
ramp completion, OFF-state preferences and schedule/cancel. Existing OFF,
arbitration, maintenance and thermal-fault tests cover the surrounding policy.
No radio timing, installed-bootloader or energized-hardware validation is claimed.
