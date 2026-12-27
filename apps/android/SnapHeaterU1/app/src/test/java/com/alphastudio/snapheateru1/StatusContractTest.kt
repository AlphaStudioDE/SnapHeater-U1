package com.alphastudio.snapheateru1

import com.alphastudio.snapheateru1.data.*
import com.alphastudio.snapheateru1.model.*
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class StatusContractTest {
    private val id = "AABBCCDDEEFF"
    private fun control() = JSONObject().put("state_revision", 8)
    private fun ble() = JSONObject().put("device_id", id).put("control", control())
        .put("on", false).put("h", false).put("f", true)
    private fun rest() = JSONObject().put("device_id", id).put("control", control())
        .put("settings", JSONObject().put("work_on", false))
        .put("runtime", JSONObject().put("heater_output_on", false).put("fan_output_on", true))

    @Test fun stopNeedsBothOutputsFromTheRightDevice() {
        for (on in listOf(true,false)) for (heat in listOf(true,false)) {
            val lan = rest()
            lan.getJSONObject("settings").put("work_on",on)
            lan.getJSONObject("runtime").put("heater_output_on",heat)
            val radio = ble().put("on",on).put("h",heat)
            for (reply in listOf(lan.toHeaterSnapshot(),radio.toBleSnapshot())) {
                requireDeviceId(reply.deviceId, id)
                assertEquals(!on && !heat,reply.stopConfirmed)
                if (reply.stopConfirmed) {
                    assertEquals(AppMode.SafeStop, reply.mode)
                    assertTrue(reply.fanOn)
                }
                assertTrue(runCatching { requireDeviceId(reply.deviceId,"11223344EEFF") }.isFailure)
            }
        }
        assertTrue(runCatching { ble().put("h",JSONObject.NULL).toBleSnapshot() }.isFailure)
        assertTrue(runCatching { rest().put("runtime",JSONObject()).toHeaterSnapshot() }.isFailure)
        for (bad in listOf(-1L, 4294967295L, 4.5, "12", JSONObject.NULL)) {
            val invalid=control().put("state_revision",bad)
            assertTrue(runCatching { ble().put("control",invalid).toBleSnapshot() }.isFailure)
            assertTrue(runCatching { rest().put("control",invalid).toHeaterSnapshot() }.isFailure)
        }
    }

    @Test fun dryingAndTemperingShowTheActualRegulatorTarget() {
        for (temp in listOf(40,55)) for (dry in listOf(true,false)) {
            val effective=if(dry) temp else temp-4
            val phase=if(dry) 0 else 1
            val mode=if(dry) 3 else 1
            val radio=ble().put("on",true).put("dry",dry).put("m",mode)
                .put("tmph",phase).put("set",temp).put("target_now",effective)
                .put("sensor_identity_candidate",2)
            val lan=rest()
            lan.getJSONObject("settings").put("work_on",true).put("isrunning",dry)
                .put("work_mode",mode).put("tempering_phase",phase).put("set_temp",temp)
            lan.getJSONObject("runtime").put("heater_effective_target_c",effective)
                .put("sensor_identity_candidate",2)
            for (snapshot in listOf(lan.toHeaterSnapshot(),radio.toBleSnapshot())) {
                assertEquals(if(dry) AppMode.Drying else AppMode.Tempering,snapshot.mode)
                assertEquals(temp,snapshot.targetC)
                assertEquals(effective,snapshot.effectiveTargetC)
                assertEquals(2,snapshot.sensorIdentityCandidate)
            }
        }
    }
}
