# SnapHeater with Fluid DIY chamber SDK v1

Fluid, the U1 screen project by Damian and Paweł, can use SnapHeater as its external chamber regulator. The Panda connects directly to the configured printer over the local network. The phone can disconnect.

## Pair a Panda

1. Configure and test the printer connection in SnapHeater. The printer needs the Fluid SDK v1 Klipper extra and its external-provider backend. A stock Moonraker installation alone does not provide the endpoint. Use one provider per printer.
2. In the printer's `[fluid_chamber]` configuration set `provider_token` to a unique secret of 64 lowercase hexadecimal characters. Set `min_target` and `max_target` within the Panda build's limits (maximum 55 °C for this build). Use whole degrees in Fluid and the slicer. Keep the SDK's cover/exhaust interlock enabled.
3. With SnapHeater stopped and cooled, connect over LAN in the Android app. Open **Settings → Fluid DIY**, enter the printer's provider token, select **Pair with Fluid**, and restart the Panda after confirmation. The equivalent authenticated Panda endpoint is `POST /api/v2/fluid/pair` with `X-DragonBreath-Auth` (Panda LAN access token) and JSON `{"fluid_provider_token":"<provider token>"}`. Keep both tokens private and use a trusted LAN.
4. Open **Settings → DIY chamber heater** on Fluid. Check that the chamber reading is current, the provider is online and the applied target is zero. Fluid and the slicer's `M141` / `M191` now share the printer's chamber target. The printer must have exactly one handler for each command.

## Control and disconnects

The printer supplies a target and a short lease. The Panda reports the current regulator target and chamber reading. A failed exchange or expired lease stops a Fluid-owned job. A fresh zero-target exchange is required before accepting another positive target. Local heating jobs remain independent. Stop an existing local job, allow cooldown and turn off scheduled preheat and Symbiont before requesting Fluid control. Fluid uses the printer's own cover policy.

A changed printer address requires pairing again. After changing the Moonraker API key, restart the Panda to load the new credentials for Fluid. To disable the integration, send the same authenticated request with an empty provider token while cold and restart.

Bench verification on a paired physical U1 and Panda is pending. Host simulation covers logical outputs only.
