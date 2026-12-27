"""Fail a software build on missing stack evidence or inadequate frame budgets.

The .su files cover project frames. The reserve is for library calls and
interrupts. These are lower bounds, never measured high-water marks.
"""
import argparse
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
RESERVE = 2048


def stack_frames(build):
    sizes = {}
    for path in (build / "esp-idf/main").rglob("*.su"):
        for line in path.read_text(encoding="utf-8").splitlines():
            origin, size, kind = line.split("\t")
            func = origin.rsplit(":", 1)[-1].split(".")[0]
            if "dynamic" in kind and "bounded" not in kind:
                raise ValueError(f"unbounded dynamic stack in {origin}")
            sizes[func] = max(sizes.get(func, 0), int(size))
    return sizes


def check(build):
    sizes = stack_frames(build)
    cfg = (build / "config/sdkconfig.h").read_text(encoding="utf-8")
    config = dict(re.findall(r"^#define CONFIG_(\w+)\s+(\d+)$", cfg, re.MULTILINE))

    def stack(name, minimum):
        value = int(config[name])
        if value < minimum:
            raise ValueError(f"{name} must be at least {minimum}")
        return value

    def task(source, name):
        src = (ROOT / "main" / source).read_text(encoding="utf-8")
        match = re.search(rf'xTaskCreate\(\s*{name},\s*"[^"]+",\s*(\w+)', src)
        if not match:
            raise ValueError(f"missing stack allocation for {name}")
        value = match[1]
        return stack(value[7:], 8192) if value.startswith("CONFIG_") else int(value)

    panel = task("physical_controls.c", "physical_task")
    ble = task("ble_control.c", "ble_command_task")
    host = stack("BT_NIMBLE_HOST_TASK_STACK_SIZE", 6144)
    safety = task("safety.c", "control_task")
    http = int(re.search(r"config\.stack_size\s*=\s*(\d+)",
                         (ROOT/"main/api_server.c").read_text(encoding="utf-8"))[1])
    if ble < 8192:
        raise ValueError("the BLE service worker requires 8192 bytes")
    checks = [
        ("panel STOP", panel, "physical_task handle_button_event stop_all_user_cycles shu1_panel_notify"),
        ("panel DRY", panel, "physical_task handle_button_event start_dry_mode shu1_panel_notify"),
        ("NimBLE read", host, "gatt_access_cb transfer_write shu1_recorder_page"),
        ("BLE reset", ble, "ble_command_task handle_control_write shu1_settings_store_factory_reset shu1_control_maintenance_begin shu1_control_maintenance_ready maintenance_cold"),
        ("BLE setup", ble, "ble_command_task handle_control_write shu1_control_network_setup_begin"),
        ("REST status", http, "api_guarded_handler settings_post_handler state_to_json add_ota_info"),
        ("REST OTA", http, "api_guarded_handler ota_update_post_handler shu1_control_maintenance_still_safe maintenance_cold"),
        ("safety", safety, "control_task shu1_heater_set shu1_fan_triac_zero_cross_stats"),
    ]
    failed = []
    for label, budget, chain in checks:
        # A missing frame can mean changed optimization. Review before changing the path.
        frames = [sizes[name] for name in chain.split()]
        used = sum(frames)
        print(f"{label:16} {used:5} / {budget:5} B   {frames}")
        if used + RESERVE > budget:
            failed.append(label)
    if failed:
        raise ValueError(f"stack reserve below {RESERVE} B for {failed}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", required=True, type=Path)
    check(parser.parse_args().build)
