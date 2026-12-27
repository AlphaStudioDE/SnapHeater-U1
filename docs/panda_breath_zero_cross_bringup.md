# Zero-cross observation for 1.0.2

Use the [driver description](panda_breath_fan_triac.md) for the actual thresholds. The original board reserves GPIO7 for the detector and GPIO3 for the fan gate. The default firmware includes live output support. An unpowered actuator fixture and independent measurement are required for initial timing qualification.

Compare the observed rising-edge intervals, rejected glitches, qualified state and gap count against an independent trace. Record both supported line frequencies and board revisions. Include startup, a lost pulse, sustained invalid cadence, recovery, reset and maximum simultaneous communication load. A stable-looking counter alone cannot validate a waveform or airflow.

Require no heat request at boot, no heat permission with invalid timing, no automatic restart after signal recovery and continued cooling where appropriate. Measure detection latency separately from the ISR timestamp and the controller cycle. See [remaining release gates](SAFETY_STATUS.md).
