# SnapHeater U1 1.0.2 installation and recovery

[Release files](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2) · [Aktualizacja po polsku](UPDATE_1.0.2_PL.md) · [Changes](RELEASE_1.0.2.md)

**Testing prerelease for original Panda Breath ESP32-C3 V1.0/V1.0.1 electronics. Hardware qualification is pending.** Do not use this package on AirGuard 300. Read the [safety status](SAFETY_STATUS.md) and [risk notice](HARDWARE_LIABILITY_DISCLAIMER.md). These instructions document the intended workflow for a qualified test. Keep powered heater tests on hold pending bench qualification.

## Choose the right update path

| Current installation | Next step |
|---|---|
| SnapHeater 1.0.1 | Check LAN access in your current app, update the APK, then use LAN to update Panda. Return to BLE only once both versions match. |
| Stock Panda Breath | Review the stock procedure below. The SnapHeater app cannot update a device that still runs stock. |
| Unknown board, unreachable device or active fault | Stop and establish device identity, recovery and a healthy idle state first. |

## Identify the files

Open **Assets** on the release page. Download the tester ZIP and extract it, or fetch the two individual files and the checksums. The automatically generated source archives contain the source code.

- `SnapHeater-U1-1.0.2-ota.bin` is an **application-only** image. Never flash it at address `0x0`.
- `SnapHeater-U1-Android-1.0.2-debug.apk` is the Android 8+ companion, version code 9, debug-signed, with visual preview disabled.
- `SnapHeater-U1-1.0.2-tester.zip` contains both files, documentation, notices, the manifest and checksums. No bootloader or partition table is distributed.

Compare the files with `SHA256SUMS.txt`. For example, in PowerShell use `Get-FileHash .\SnapHeater-U1-1.0.2-ota.bin -Algorithm SHA256`. The internal list covers the payload. The separate list also covers the ZIP. A matching digest verifies file integrity. Confirm the source independently because firmware signatures are not enforced.

## Before changing firmware

Confirm the board revision and a recovery route for this exact device. Retain your own private backup if one is safely available. Never post a flash dump or credentials. Stop all heating, cancel scheduled work and let cooling finish. Resolve any fault before continuing. Ensure reliable power and network connectivity. Do not hold panel buttons at boot or work on exposed mains circuitry.

## From stock

The intended path uses the manufacturer's web firmware updater with the application BIN alone. Compatibility with each installed stock bootloader remains unverified. If the stock updater rejects it, stop and record the reason. Do not erase flash or substitute a whole-chip write. After a successful boot, confirm the firmware version and idle state. Use the matching Android app to pair over BLE, join Wi-Fi and configure the LAN token.

## Upgrading an existing SnapHeater

1. **Prepare LAN first.** The 1.0.2 BLE protocol requires matching firmware and app versions. Before replacing the old app, confirm that the correct Panda already joins Wi-Fi and that you have its LAN address and access token. If necessary, use the matching old app's BLE setup first. Do not proceed if LAN access cannot be verified.
2. Install the matching 1.0.2 Android APK. The published 1.0.1 and 1.0.2 APKs have the same application ID and [Android signing certificate](https://developer.android.com/studio/publish/app-signing). If Android rejects it, preserve your data and investigate the signing mismatch. Do not remove the old installation to force an update.
3. Connect over LAN to the known device. Verify its full ID and status. Select **Turn heating off**, cancel schedules and wait for an explicit OFF confirmation. A paused job is still a job. The fan must have stopped.
4. Open **Settings → Firmware update (OTA)** and enable **Allow updates over LAN**. This option is stored on the Panda and defaults to off. Wait for readiness. In 1.0.2 both instantaneous and averaged readings must remain below 30 °C for at least five seconds with fresh sensors and valid synchronization. An older installed image enforces its own checks until upgraded. Never adjust calibration to bypass this condition.
5. Select **Choose .bin file**, choose the OTA BIN, verify the intended device and confirm **Upload and restart**. The update writes the inactive application slot. Keep power and the network stable. BLE does not transfer firmware.
6. Reconnect after restart. Confirm the same device ID, firmware version 1.0.2 and a healthy local self-test. A successful upload alone does not establish a successful boot. If the outcome is uncertain, check the device before any retry. Turn LAN updates back off after verification.

### Check what actually booted

From the same trusted LAN, open `http://PANDA_IP/api/health` with the device's actual IP address. Verify `device_id`, `version` equal to `1.0.2` and `true` for `ok`, `self_test` and `control_healthy`. For the published BIN, `image_id` must match `app_elf_sha256` in `manifest.json`. These checks cover software state. They cannot verify SSR isolation or fan rotation.

If the old version appears or the result is uncertain, keep heating off and check the reported version and errors before any further action. A bootloader with [rollback support](https://docs.espressif.com/projects/esp-idf/en/v5.3.3/esp32c3/api-reference/system/ota.html) may have returned to the previous slot.

An unexpected restart during a heating session may leave a fault latch. Resolve the cause and let cooling finish before using **Clear fault** where available. Never restart a job to test an unresolved fault. Stop testing and obtain qualified assistance if behavior, noise, temperature or odor is abnormal.

## Return to original Panda Breath firmware — step by step

This route requires a running SnapHeater reachable over LAN. Returning to stock has not been qualified on every board and bootloader combination.

1. In the [official Panda Breath firmware directory](https://github.com/bigtreetech/Panda_Breath/tree/master/Firmware), identify the correct version for the board and download the manufacturer's actual application `.bin`. Check its release notes. Do not select `generic.bin`, a full dump, a ZIP, a bootloader or a partition table.
2. Connect to the intended Panda over LAN with its saved token. Confirm its full ID and current readings. Select **Turn heating off**, cancel schedules, wait for confirmed OFF and full cooldown, then check the readiness conditions above.
3. In **Settings → Firmware update (OTA)** enable **Allow updates over LAN**. Tap **Choose .bin file**, select the official application and confirm **Upload and restart**. The updater recognizes project identity `panda_breath` and verifies the image and transfer. If it refuses the file, stop and record the exact message. Never force the write.
4. Keep power stable through restart. Stock firmware does not expose SnapHeater services. Follow the [manufacturer's network instructions](https://github.com/bigtreetech/docs/blob/master/docs/Panda_Breath.md) and check the version in the stock web interface. Confirm plausible readings and idle behavior. Network settings may differ.
5. If the result is uncertain, check which interface and version are running before any retry. If neither firmware is reachable, phone OTA cannot recover the unit. Obtain qualified assistance. A later update may have overwritten the former stock slot. Restoring an application cannot repair damaged hardware.
