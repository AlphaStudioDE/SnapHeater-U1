# Panda Breath fan and zero-cross control

The 1.0.2 default build enables both output drivers and the panel. Boot starts with the heater command OFF. The stock board map uses GPIO3 as the active-high optotriac gate and GPIO7 as the rising-edge zero-cross input with pull-up.

The fan method follows [plastikman's DragonBreath fan control](https://github.com/plastikman/DragonBreath/blob/main/components/pb_fan/pb_fan.c). The driver raises the gate on an accepted edge, holds it for ON and drives it low for OFF. Never use PWM, phase chopping, a forced HIGH fallback or a delayed pulse train here. The printer ventilation curve applies only to the printer.

## Two different checks

1. **Fan driver.** Edges less than 4,000 µs apart are discarded. The driver's 100 ms presence limit is separate from permission to heat.
2. **Heat permission.** Require eight consecutive intervals in a single band of 7,500–9,100 µs or 9,200–11,000 µs. A change of band or an invalid interval interrupts qualification. A sample older than 22 ms is stale. An active heating session loses permission after a detected interruption. Cooling can recover without restarting heat.

The [reference filter](https://github.com/plastikman/DragonBreath/blob/main/components/pb_fan/include/pb_fan_zc_filter.h) describes nominal half-cycles of about 8.33 and 10 ms. The acceptance bands, count and stale threshold above are **SnapHeater engineering assumptions** pending measurement. The 22 ms value is a data freshness test, **not a guaranteed electrical cutoff time**. The controller checks freshness on its own schedule.

The firmware observes the requested gate and signal timing. It has no tachometer and cannot prove that the fan turns, that air moves or that an SSR has opened. See [safety status](SAFETY_STATUS.md) and [third-party notices](../THIRD_PARTY_NOTICES.md).
