# SnapHeater U1 1.0.2

The Android app sends deliberate jobs to an original Panda Breath. The controller runs local jobs without the phone. Phone disconnection does not cancel an accepted local job. Printer-aware jobs depend on current printer state. A FluidU1 job also requires the printer provider lease.

## User-visible behavior

- Start from OFF with no separate arming action. The app shows fault conditions before allowing a new job. Clearing a fault leaves the heater off.
- Preheat, manual hold, drying at 40–55 °C and standalone tempering can run without printer integration. Pause suspends heat demand and retains the task. STOP cancels it. Fan cooldown may continue.
- AUTO honors printer pause policy and stops after cancellation, shutdown or loss of required status. AUTO + Tempering starts its ramp only after completion of the tracked print. A positive target never implies actual SSR current.
- The phone stores history locally. When recording is enabled the controller retains up to 720 samples at ten-second intervals in volatile memory. Overwritten data and restarts can leave gaps. Critical events receive priority. Notification delivery depends on the phone.
- BLE uses framed transactions. Firmware updates require LAN, permission, cold status and a verified application image. The APK contains no accessible disconnected preview in the default build.

See [feature boundaries](../FEATURE_MATRIX.md), [release changes](RELEASE_1.0.2.md), [operator instructions](INSTALL_1.0.2.md) and [remaining hardware checks](SAFETY_STATUS.md).
