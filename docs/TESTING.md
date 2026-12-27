# Offline verification for 1.0.2

Use [the build guide](TESTER_BUILD.md) first. The Android tests generate Kotlin payload fixtures for the firmware parser tests. Keep the ESP-IDF environment active and use a native Clang for host tests.

```sh
export CC=clang SHU1_TEST_CONFIG=build-102/config
python -B -m unittest discover -s tests -p 'test_*.py' -v
clang -std=c11 -Wall -Wextra -Werror -Itests/stubs -Imain main/control_lease.c tests/control_arbiter_host_test.c -o build-102/arbiter
build-102/arbiter
bash tests/check_ota_contract.sh
python tools/check_stack.py --build build-102
```

In PowerShell set `$env:CC` and `$env:SHU1_TEST_CONFIG` and use the same Python commands. The Windows concurrency test additionally compiles `tests/safety_state_host_test.c` with actual mutexes and production control sources.

## 1.0.2 regression set

The baseline contains 126 Python tests, including one test running 97 control scenarios, plus 35 Kotlin unit tests. Additional checks cover real Windows mutexes, the control arbiter and the OTA contract. Always read the current run's reports when the suite changes.

## Review criteria

- Run the full Python suite, including production-loop simulations, boot selection, OTA integrity, thermal limits, pressure on the event buffer, BLE fragmentation and interruption. Require every subtest to pass.
- Review Android unit tests, lint and all localization keys. Confirm the tester app's preview flag is false and compare version code, app ID and APK certificate.
- The stack checker sums selected ESP-IDF compiler `.su` frames and requires 2,048 bytes of remaining budget. A missing frame fails the check. For an inlined panel handler the tool accepts direct calls only after confirming both paths and the task frame against the linked ELF. These lower bounds omit some frames, interrupts and library calls. Measure the actual high-water marks separately.
- Check the ZIP, internal payload checksums, BIN/ELF relationship and commit identity. [Automated checks](../.github/workflows/verify.yml) run without publication or device access.

## Checks outside CI

Verify small-screen layouts, large text, rotation, process death, two saved devices, Android background delivery, interrupted STOP and OTA over real BLE and LAN. Confirm uncertain operations stay unconfirmed and ON is never automatically repeated. Test printer pause, cancellation, completion and provider expiry on the paired system. Use [bench procedures](HIL.md) and [electrical acceptance criteria](SAFETY_STATUS.md) separately.
