# Safety status for 1.0.2

**Testing prerelease. Hardware qualification is open.** The downloadable build includes live actuator support. Keep powered heater tests on hold until the relevant checks below have been completed on a qualified bench. The [risk notice](HARDWARE_LIABILITY_DISCLAIMER.md) applies throughout.

## What the software requests

- The default Panda Breath build includes the heater SSR, fan TRIAC and panel buttons. Boot requests OFF. A normal job requires an explicit command and runtime permission. An interrupted heating session may leave a fault latch. Clear it only after resolving the cause and verifying safe conditions. Clearing a fault does not restart the job.
- The target ceiling is 55 °C. Chamber and PTC hard trips are 85 °C and 105 °C. Invalid sensors, hard thermal trips and loss of qualified zero-cross block heating. Returning zero-cross alone cannot restart a stopped job. Negative offsets cannot hide a hotter safety reading.
- Only a suspicion of unchanged plausible readings uses a time-limited acknowledgement window. Check the actual condition before responding. Phone notifications may be delayed or lost. The local controller enforces the timeout. The [sensor identity check](SENSOR_IDENTITY_EXPERIMENT.md) does not reassign the sensors.
- OFF and faults may require continued cooling. A commanded fan and a valid electrical timing signal cannot establish actual airflow. The airflow advisory is a heuristic. See [fan control](panda_breath_fan_triac.md).
- OTA is for an idle, cooled device with healthy local diagnostics. A pending image is subject to local startup checks. Actual rollback depends on the installed bootloader and previous slot as described in the [ESP-IDF OTA documentation](https://docs.espressif.com/projects/esp-idf/en/v5.3.3/esp32c3/api-reference/system/ota.html). A file digest alone cannot authenticate its origin.

## Release gates requiring independent evidence

| Check | Evidence still needed |
|---|---|
| Electrical behavior | For each supported board and line frequency, capture gate and SSR timing at boot, reset, watchdog failure, STOP and loss or return of synchronization. Confirm sensor mapping and actual cooling. |
| Timing and resources | Measure worst-case OFF latency and task stack high-water marks under simultaneous panel, BLE, HTTP, Wi-Fi and storage activity. Static frame sums exclude library and interrupt overhead. |
| Fault containment | Verify independent protection against stalled airflow, a stuck output and thermal runaway. Software cannot open a physically shorted switch. |
| Communications | Verify phone permissions, bonds, small MTU, reconnect, interrupted writes, two saved devices, live printer events and the optional FluidU1 provider. |
| Update and recovery | Establish stock bootloader compatibility, interrupted upload behavior, slot identity, acceptance, explicit rollback and return to stock on a suitable isolated test fixture. |

Record the board revision, image identity, conditions and results. Neither a green software build nor an APK confirmation establishes physical isolation. Use qualified assistance for electrical work. Do not operate unattended or bypass a safety block.
