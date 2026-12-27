#!/usr/bin/env python3
import importlib.util
import json
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("snapheater_hil", ROOT / "tools" / "hil.py")
hil = importlib.util.module_from_spec(SPEC)
assert SPEC.loader
SPEC.loader.exec_module(hil)


class HilRunnerTest(unittest.TestCase):
    def test_dotted_expectations_and_operators(self):
        hil.check_expectations(
            {"http_status": 200, "state": {"owner": "rest", "count": 3}},
            {"http_status": 200, "state.owner": "rest", "state.count": {"gte": 2}},
        )

    def test_variable_substitution(self):
        value = hil.substitute({"json": {"lease_id": "$lease"}}, {"lease": "abc"})
        self.assertEqual(value["json"]["lease_id"], "abc")

    def test_heat_detection(self):
        self.assertTrue(hil.requests_heat({"method": "POST", "json": {"work_on": True}}))
        self.assertFalse(hil.requests_heat({"method": "POST", "json": {"work_on": False}}))

    def test_lost_start_reply_triggers_one_off_without_replay(self):
        class Fixture:
            def __init__(self):
                self.calls=[]
            def request(self,req,timeout):
                self.calls.append(req["json"])
                if req["json"].get("work_on"):
                    raise OSError("no reply")
                return dict(http_status=200,device_id="ABCDEF112233",
                            settings=dict(work_on=False),runtime=dict(heater_output_on=False))
        transport=Fixture()
        scenario={"steps":[{"request":{"method":"POST","path":"/api/settings","json":body}}
                    for body in ({"safe_stop":True},{"work_on":True})]}
        import contextlib
        import io
        with contextlib.redirect_stdout(io.StringIO()) as attempts:
            result=hil.run_scenario(transport,scenario,"devboard",False,{})
        self.assertIn("no reply",attempts.getvalue())
        self.assertFalse(result["passed"])
        self.assertTrue(result["steps"][-1]["off_confirmed"])
        self.assertEqual(transport.calls,[{"safe_stop":True},{"work_on":True},{"safe_stop":True}])

    def test_scenarios_parse_and_start_safe(self):
        for path in sorted(hil.SCENARIO_DIR.glob("*.json")):
            scenario = hil.load_scenario(path)
            self.assertTrue(scenario["steps"], path)
            first = scenario["steps"][0]["request"]
            self.assertEqual(first["path"], "/api/settings", path)
            self.assertTrue(first["json"].get("safe_stop"), path)

    def test_boot_confirmation_rejects_stale_boot_wrong_device_and_rollback(self):
        variables = dict(device="ABCDEF112233",old_boot="old",new_slot="app1",image_id="new image",
                         old_slot="app0",old_image="old image",version="1.0.2")
        def expectations(name):
            step = hil.load_scenario(hil.SCENARIO_DIR / name)["steps"][-1]
            return hil.substitute(step["expect"], variables)
        cycle, rollback = expectations("ota-cycle.json"), expectations("ota-rollback.json")
        response = dict(http_status=200,ok=True,self_test=True,control_healthy=True,boot="fresh",
                        device_id=variables["device"],version="1.0.2",slot="app1",image_id="new image")
        hil.check_expectations(response,cycle)
        for key,bad in dict(boot="old",device_id="other",slot="app0",image_id="old image",self_test=False,control_healthy=False).items():
            with self.assertRaises(hil.HilError):
                hil.check_expectations({**response,key:bad},cycle)
        response.update(slot="app0",image_id="old image")
        hil.check_expectations(response,rollback)
        with self.assertRaises(hil.HilError):
            hil.check_expectations(response,cycle)

    def test_panda_suite_has_no_ota_write(self):
        for path in sorted(hil.SCENARIO_DIR.glob("*.json")):
            raw = json.loads(path.read_text(encoding="utf-8"))
            if "panda" in raw.get("targets", []):
                self.assertFalse(raw.get("requires_ota_write", False), path)


if __name__ == "__main__":
    unittest.main()
