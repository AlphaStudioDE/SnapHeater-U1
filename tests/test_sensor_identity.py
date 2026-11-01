import unittest
from pathlib import Path
import test_panda_hardware as harness


class SensorIdentityTests(unittest.TestCase):
    def test_observer_scenarios(self):
        program = (Path(__file__).parent / 'sensor_identity_host_test.c').read_text(encoding='utf-8')
        harness.PandaHardwareTests.compile(self, harness.BASE, program, run=True)

    def test_observer_has_no_actuator_or_mapping_authority(self):
        source = (harness.ROOT / 'main/sensor_identity.h').read_text(encoding='utf-8')
        for forbidden in ('gpio_', 'nvs_', 'shu1_heater_', 'shu1_ntc_set_', 'malloc(', 'ESP_LOG'):
            self.assertNotIn(forbidden, source)
        safety = (harness.ROOT / 'main/safety.c').read_text(encoding='utf-8')
        self.assertEqual(safety.count('identity_watch.result'), 1)
        self.assertIn('rt.sensor_identity_candidate = (unsigned)identity_watch.result;', safety)


if __name__ == '__main__':
    unittest.main()
