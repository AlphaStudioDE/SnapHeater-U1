# SnapHeater U1 1.0.0 — experimental testing release

**For supervised testing only. Not stable, certified or hardware-qualified.**
The 1.0.0 version number does not change that status. Read the
[risk notice](HARDWARE_LIABILITY_DISCLAIMER.md) before installing.

Custom firmware for original Panda Breath electronics, with an Android companion
and Snapmaker U1 integration. Existing modes include preheat, drying, manual hold,
printer-aware Auto standby and Auto standby + Tempering. The Panda executes
accepted local jobs independently of the phone connection.

## New since 0.9.10

- Passive thermistor identity observation compares positive temperature responses
  while logical SSR output is ON. Relative growth is used instead of requiring
  a fixed temperature rise per second; evidence must persist across windows.
- Read-only `sensor_identity_candidate` is exposed through REST and BLE:
  0 unknown, 1 normal candidate, 2 swapped candidate, 3 conflict, 4 inconclusive.
- No additional heating pulses, channel swaps, calibration changes or modified
  safety limits. **This does not correct swapped thermistors.** External heat or
  sensor defects can mislead the observer; its thresholds are not hardware-qualified.
- Android version 1.0.0 / code 7. Public APK has disconnected preview disabled.
  The observer has no dedicated Android screen yet.

See [observer design and limitations](SENSOR_IDENTITY_EXPERIMENT.md).

## Downloads and installation

- `SnapHeater-U1-1.0.0-ota.bin`: application-only OTA image.
- `SnapHeater-U1-Android-1.0.0-debug.apk`: Android 8+ testing build, not a production-signed APK.
- `SnapHeater-U1-1.0.0-tester.zip`: firmware, APK, instructions, notices and licenses.
- `SHA256SUMS.txt` and `manifest.json`: integrity and source/build provenance.

Follow [installation, OTA and return-to-stock instructions](INSTALL_1.0.0.md).
Update Android in place to retain data. Firmware OTA requires LAN, stopped work,
completed cooling and both fresh valid sensor readings below 30 C. The app does
not auto-download firmware. Never bypass admission checks.
**Never write this application BIN at 0x0.** No stock dump, credentials,
bootloader or replacement partition table is distributed. Old release assets
remain unchanged.

## Verification boundary

Release checks: 116 host tests (including 67 production control-loop scenarios),
28 Android unit tests, the real-mutex safety test, and ESP32-C3/Android builds.
No energized-device qualification or hardware flashing was performed.

Host simulations and firmware/Android builds do not establish electrical or
thermal safety. Real TRIAC/SSR behavior, fan airflow, reset/watchdog timing and
interrupted OTA/stock bootloader recovery require device-level validation.
An SSR/TRIAC failed short cannot be switched off by software. SHA-256 checks file
integrity, not publisher identity; cryptographic firmware signatures are not enforced.
Continuously supervise testing, stop use on abnormal behavior and report issues.
See [safety status](SAFETY_STATUS.md).

Thanks to [plastikman / DragonBreath](https://github.com/plastikman/DragonBreath)
for the hardware discoveries that made this project revival possible. This is
an independent project, not a manufacturer- or DragonBreath-endorsed release.
