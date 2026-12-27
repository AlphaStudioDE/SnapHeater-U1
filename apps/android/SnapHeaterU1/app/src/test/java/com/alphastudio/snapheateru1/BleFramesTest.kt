package com.alphastudio.snapheateru1

import com.alphastudio.snapheateru1.ble.BleFrames
import com.alphastudio.snapheateru1.data.requireDevice
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class BleFramesTest {
    @Test fun packetLimitsAndFrozenReads() {
        for (size in listOf(511,512,513,616,1024)) for (mtu in listOf(23,247,256,517)) {
            val text = "a".repeat(size-4) + "🔔"
            val raw = text.encodeToByteArray()
            val parts = BleFrames.command(raw,mtu,17)
            val read = BleFrames.Read(1,17)
            var value: String? = null
            for ((index,part) in parts.withIndex()) {
                assertTrue(part.size <= minOf(mtu-3,512))
                part[1]=1
                assertArrayEquals(read.request().copyOf(6),part.copyOf(6))
                value = read.accept(part)
                if (index != parts.lastIndex) assertNull(value)
            }
            assertEquals(text,value)
            assertTrue(runCatching { BleFrames.Read(1,17).accept(parts.last()) }.isFailure)
            assertTrue(runCatching { BleFrames.Read(1,18).accept(parts.first()) }.isFailure)
        }
        assertTrue(runCatching { BleFrames.command(ByteArray(1025),247,17) }.isFailure)
    }

    @Test fun wrongOrMissingIdCannotConfirm() {
        val id="ABCDEF112233"
        val obj=JSONObject().put("device_id",id.lowercase())
        requireDevice(obj,id)
        assertTrue(runCatching { requireDevice(obj,"EEEEEE112233") }.isFailure)
        assertTrue(runCatching { requireDevice(JSONObject(),id) }.isFailure)
    }
}
