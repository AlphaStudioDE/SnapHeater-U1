/*
 * SnapHeater U1 · 1.0.2
 * SPDX-License-Identifier: MIT
 */
package com.alphastudio.snapheateru1.examples

import com.alphastudio.snapheateru1.data.jobPayload
import com.alphastudio.snapheateru1.model.AppMode
import com.alphastudio.snapheateru1.model.HeaterSnapshot
import org.json.JSONObject

/** Payload examples inside the Android module. No connection or automatic retry.
 * Supply a fresh status from the pinned session, after explicit user action.
 * The app's GATT client handles authentication, framing and readback.
 */
object SnapHeaterBleContract {
    fun preheat(live: HeaterSnapshot, expectedId: String, targetC: Int, holdMinutes: Int): JSONObject {
        require(expectedId.matches(Regex("[0-9a-fA-F]{12}")) && expectedId.equals(live.deviceId, true))
        require(live.controlStateRevision > 0 && live.stopConfirmed)
        require(!live.faultLatched && !live.faultInhibited && !live.scheduledPreheatEnabled)
        require(targetC in 30..55 && holdMinutes in 1..240)
        // The shared Android builder includes expected_revision from live.
        return live.copy(mode = AppMode.Preheat, targetC = targetC, preheatHeatSoakMin = holdMinutes)
            .jobPayload()
    }

    fun stop(): JSONObject = JSONObject().put("safe_stop", true)
}
