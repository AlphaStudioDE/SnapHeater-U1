# Changelog

## SnapHeater U1 1.0.2 testing prerelease

- [Downloads](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2) · [Upgrade from 1.0.1](docs/INSTALL_1.0.2.md) · [Aktualizacja po polsku](docs/UPDATE_1.0.2_PL.md)
- Reduced stack use during panel STOP and BLE service operations. Recheck cooling after a temperature rebound.
- Stop AUTO on invalid print context. Keep FluidU1 deadlines independent of preference writes. Enforce consistent drying targets.
- Match device identity, confirm OFF, page BLE snapshots and strengthen OTA eligibility and startup diagnostics.
- See [release notes](docs/RELEASE_1.0.2.md) and [unverified hardware behavior](docs/SAFETY_STATUS.md).

## SnapHeater U1 1.0.1 experimental testing release

- Pair SnapHeater with the FluidU1 DIY chamber heater screen from Android settings over LAN. A FluidU1-owned job stops if the connection fails or its control lease expires.
- Review print phases, time at target and measured temperature stability. After reconnecting, select recovered intervals in the temperature chart.
- Improve passive thermistor identification and preserve Android export context while selecting a file.

The package contains the app-only OTA image and Android testing APK (version code 8). Hardware qualification is pending. Supervise testing on original Panda Breath hardware.

## 1.0.0 — 2026-11-01 experimental testing prerelease

- Add a passive thermistor identity observer comparing positive temperature
  response during applied logical SSR ON; expose `sensor_identity_candidate`
  over BLE and REST. This is a candidate only, not automatic channel swapping,
  a sensor-wiring guarantee or a new safety interlock. No test heating pulses.
- Preserve physical mapping, thermal cutoffs, TRIAC timing and OTA interlocks.
- Android 1.0.0 / version code 7, with disconnected preview disabled in the
  public APK. No new Android sensor-identity screen in this release.
- Include matching application-only BIN, APK, ZIP, provenance and checksums.
- Version 1.0.0 does not denote hardware qualification or stable status.
  See [observer limitations](docs/SENSOR_IDENTITY_EXPERIMENT.md).

## 0.9.10 — 2026-10-06 experimental testing prerelease

- Replace the old PID/10-second SSR window with local 1 C hysteresis control,
  following DragonBreath's v1.1.19 default. Keep the 55 C target ceiling and
  existing thermal, ZC, OFF, fault-latch and OTA interlocks.
- Keep airflow warm-up observation across SSR OFF/foldback cycles; qualify it
  with applied ON time and avoid treating normal target holding as failed rise.
- Diagnose raw invariance per sensor, including continuous heating. Activity in
  another sensor does not cancel the warning; retain the fixed 5-minute deadline.
- Android version code 6 (version name 0.9.10): chamber/PTC/both sensor identity in freeze warnings,
  notifications and history, with explicit unknown fallback for older firmware.
  Read-only sensor identity is supplied over BLE and REST; deadlines are unchanged.
- 114 host unittest tests, including 67 production-loop scenarios, 28 Android
  unit tests, and the
  real-mutex safety test pass. ESP-IDF 5.3.5 ESP32-C3 tester build passes.
- Includes new matching OTA BIN, APK, tester ZIP, instructions and SHA-256 values.
  Not hardware-qualified. Existing 0.9.9 release assets remain unchanged.
- See [details and remaining limits](docs/CONTROL_SAFETY_UPDATE.md).

## 0.9.9 Android correction — version code 4

- Public APK: removed disconnected-device preview entry and gated restored state.
- Local-only `-PlocalPreview=true` build: synthetic History chart and events for
  screenshots, isolated from storage/transports; labeled `0.9.9-preview`.
- Added history data/range tests. Firmware binary remains unchanged.

## 0.9.9 — packaged testing prerelease

- New public numbering: firmware/app 0.9.9, Android version code 3.
- Includes autonomous jobs, pause, history catch-up/export, events, usage counters,
  Moonraker configuration, Symbiont supervision and validated inactive-slot OTA.
- Fixes Keep Warm reactivation after OFF, HTTP receive/drain blocking and BLE
  embedded-NUL truncation. Version changes now reconfigure the ESP app descriptor.
- Refreshed feature/status documentation, installation package, Android testing
  APK, checksums, project story and supervised-testing risk notice.
- 107 Python and 24 Android unit tests; host safety test and builds pass.
- Not stable or hardware-qualified. Earlier 1.x entries are historical source labels.

## 2026-09-06 — Android and autonomous Panda integration

- Refreshed localized Android UI, mode icons, app artwork and isolated preview.
- Added saved devices/names, Wi-Fi provisioning with bounded error reporting,
  printer discovery and printer-dependent mode gating.
- Accepted jobs continue locally after phone disconnection; safety limits remain.
- Added all-mode advisory virtual-door notifications and timestamped receipts.
- Unified REST/BLE activation and settings payloads; fixed AUTO cancellation,
  preheat/drying starts, exact drying duration and settings writes while OFF.
- Added standalone tempering, scheduler controls and encrypted Android storage
  for BLE-provisioned REST credentials with read-only access verification.
- Verification: 58 Python tests, Kotlin payload test, real-mutex safety host
  test, Android build and ESP-IDF tester build passed locally.
- No energized hardware qualification or new binary release is claimed.

## September 2026 development update

- Hardened shared control arbitration, unconditional OFF, leases and BLE heartbeats.
- Added persistent zero-cross-loss shutdown: signal recovery cannot resume an armed session.
- Hardened sensor/thermal handling, watchdog failure inhibition and SSR-before-NVS ordering.
- Added OTA maintenance exclusion and inactive-slot validation/rollback checks.
- Removed production demo state; retained Android BLE/REST and U1 workflows.
- Added offline regressions and public safety/verification status, including remaining limits.
- This source update is not a hardware-qualified binary release.

## v1.9.5-dev - DragonBreath hardware recovery

- Added explicit project-revival credit to `plastikman`, author and maintainer of DragonBreath, whose reverse-engineering and hardware-validation work made the Panda Breath recovery possible.
- Restored SnapHeater U1 as firmware for original Panda Breath V1.0/V1.0.1 electronics while retaining the Android, BLE, REST and U1 workflows.
- Adapted the DragonBreath-validated GPIO map: heater SSR GPIO18, held fan gate GPIO3, zero-cross GPIO7, NTC ADC channels 0/1 and Rref strap GPIO19.
- Replaced phase-angle gate pulses with zero-cross-qualified held-gate ON and immediate OFF.
- Added the stock 114-point NTC table, calibrated ADC conversion and 33k/82k reference-resistor detection.
- Added 5-sample control averaging, instantaneous sensor trips, persisted bounded NTC offsets and exact open/short ADC thresholds.
- Added an 85 C chamber hard cutoff, 105 C hard PTC cutoff, board-specific soft foldback and explicit non-automatic Output Safety Latch arming.
- Ported DragonBreath's PID constants, filtered derivative, approach caps and 10-second time-proportioning window.
- Added a persistent NVS heater-fault latch that survives reboot and requires an explicit safe clear request.
- Replaced the old K1/K2/K3 assumptions with Power/Auto/On/Dry GPIO9/8/10/2 and LED GPIO6/5/4 mappings, including held-at-boot strap protection and the GPIO21/UART0 Power LED conflict.
- Kept repository outputs disabled by default and added a non-heating `sdkconfig.panda-safe.defaults` hardware-layer build profile.
- Removed the direct heater-probe path completely; all heating now requires the normal PID path, valid sensors, zero-cross-confirmed fan and runtime safety latch.
- Added shared REST/BLE/physical session ownership with device-issued leases, exact heartbeats, mandatory state revisions, stale-command rejection, unconditional OFF and force-off takeover.
- Added authenticated app-only OTA to the inactive stock-layout slot, streamed SHA-256, ESP image/project identity validation, delayed reboot, healthy-start rollback confirmation and validated inactive-slot/stock return.
- Added a SnapHeater REST HIL runner, non-destructive ownership/OTA-guard scenarios, an explicit devboard-only OTA cycle and host tests for the HIL parser and OTA safety contract.

## v1.9.4-dev - Superseded TRIAC fan experiment

- Added Panda Breath TRIAC fan control using GPIO7 zero-cross detection and GPIO3 gate pulses.
- Added Kconfig tuning for AC mains frequency, gate pulse width, phase delay and fan run percent.
- Routed normal fan requests and fan probe pulses through the TRIAC/zero-cross driver.
- Build-enabled normal heater output for the accepted Panda Breath map while keeping runtime safety checks and the Output Safety Latch.
- Exposed TRIAC fan parameters in REST and BLE diagnostics.

> Superseded in v1.9.5: the pulse/phase-angle model was incorrect for original
> Panda Breath electronics and must not be restored.

## v1.9.3-dev - Accepted Panda Breath firmware baseline

- Promoted the Panda Breath GPIO map from candidate wording to the accepted public firmware baseline.
- Added `CONFIG_SHU1_ZERO_CROSS_GPIO=7` and exposed zero-cross GPIO in REST/BLE diagnostics.
- Added the accepted K1/K2/K3 LED GPIO defaults while keeping physical button actions disabled by default.
- Replaced REST `hardware_pins` as the primary pin map field and kept `inferred_pins` as a deprecated compatibility alias.
- Kept normal heater output and GPIO probe disabled by default for public builds.

## v1.9.2-dev - ESP-IDF build readiness

- Refined Panda Breath GPIO verification candidates and kept shared GPIO7 disabled by default.
- Persisted Android mode settings in app state and added an explicit confirmation action.
- Expanded the Android app shell to cover the current firmware feature surface and added a firmware-to-app map.
- Added mode-specific Android settings panels after selecting a workflow.
- Preserved Android app session, tab and mock state across screen rotation.
- Restored semantic status colors for Android temperature and safety values.
- Reworked the Android app palette toward black, white and orange SnapScreen-style visuals.
- Added the Android app connection entry screen with Demo mode flow.
- Added the Android Gradle Wrapper and verified `assembleDebug` with a local Android SDK.
- Added Android app build setup notes for the first local Gradle sync/build.
- Added project acknowledgements for community help and participation.
- Added a hardware liability disclaimer for Panda Breath-style and DIY heater use.
- Added a generic original-firmware restoration image and back-to-original flashing instructions.
- Split the Android app prototype into model, data, BLE, theme, component and screen layers.
- Added a SnapScreen-like mobile UI flow document and EN/PL/DE localization resource start.
- Added an iOS target placeholder so mobile work can remain organized under `apps/`.
- Added an Android companion app Compose UI prototype under `apps/android/SnapHeaterU1`.
- Added DIY reference hardware documentation with BOM, wiring diagram and validation checklist.
- Added DIY sourcing examples with budget-oriented part families and AliExpress search links.
- Added an example 24 V / 300 W DIY shopping cart with expected budget prices.
- Added a staged safety unlock procedure for GPIO probe, heater probe and normal heater output.
- Added a hardware bring-up checklist for the first physical Panda Breath-style board session.
- Verified the firmware skeleton builds for ESP32-C3 with ESP-IDF v5.3.5.
- Set the default flash size to 4 MB to match the Panda Breath-style partition layout.
- Fixed build issues around configuration defaults, temperature history sizing and compiler warnings.
- Updated ADC attenuation naming for ESP-IDF v5.3 compatibility.
- Kept normal heater output and GPIO probe disabled by default.

## v1.9.1-dev - Attribution and origin readiness

- Added AUTHORS.md, NOTICE.md, PROJECT_ORIGIN.md and BRANDING_AND_ATTRIBUTION.md.
- Added MIT SPDX headers to source files.
- Clarified project origin, upstream authorship and fork attribution guidance.
- Kept the project under MIT while documenting attribution expectations and contest/community clarity.

## v1.9.0-dev - BIN analysis and restore readiness

- Added flash backup/restore documentation.
- Added clean-room binary findings notes.
- Added BIN analysis limits and hardware-verification checklist.

## v1.8.0-dev - GitHub public package preparation

- Added GitHub-oriented README.
- Added Mermaid architecture diagrams.
- Added dual-package structure in the release ZIP: working project and public GitHub project.
- Added public-facing project highlights.
- Added repository hygiene files such as `.gitignore`.
- Removed internal research notes from the public folder.

## v1.7.0-dev - Test readiness

- Added central board configuration header.
- Added feature matrix.
- Added build and test plan.

## Earlier development milestones

The firmware skeleton includes the following major feature groups:

- Snapmaker U1 / Moonraker integration
- BLE control layer
- Physical controls and status LEDs
- Preheat, hold, drying and tempering workflows
- Material-aware chamber logic
- Anti-warp and large-print features
- Safe overnight, safety latch and setup validation
- Virtual door/open-lid detection
- Heater health, filter life and energy estimate
- Demo/showcase mode
- U1 Symbiont Mode
