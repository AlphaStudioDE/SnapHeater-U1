package com.alphastudio.snapheateru1.ble

import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Match main/ble_frames.h. Split bytes, never UTF-16 characters or decoded fragments. */
internal object BleFrames {
    const val header = 8
    private fun frame(kind: Int, id: Int, offset: Int, total: Int, size: Int) =
        ByteBuffer.allocate(size).order(ByteOrder.LITTLE_ENDIAN)
            .put(0xa1.toByte()).put(kind.toByte()).putShort(id.toShort())
            .putShort(offset.toShort()).putShort(total.toShort())

    fun command(payload: ByteArray, mtu: Int, id: Int): List<ByteArray> {
        require(payload.size in 1..1024 && mtu >= 23 && id in 1..65535)
        val part = minOf(mtu - 3, 512) - header
        return (payload.indices step part).map { offset ->
            val count = minOf(part, payload.size - offset)
            frame(0, id, offset, payload.size, header + count).put(payload, offset, count).array()
        }
    }

    class Read(private val kind: Int, private val id: Int, private val after: Long = 0) {
        private var bytes: ByteArray? = null
        private var offset = 0
        init { require(kind in listOf(1,3,4,5) && id in 1..65535 && after in 0..4294967295L) }
        fun request(): ByteArray = frame(kind,id,offset,bytes?.size ?: 0,12).putInt(after.toInt()).array()
        fun accept(page: ByteArray): String? {
            require(page.size in (header+1)..512)
            val h = ByteBuffer.wrap(page).order(ByteOrder.LITTLE_ENDIAN)
            require(h.get() == 0xa1.toByte() && h.get().toInt() == kind && h.short == id.toShort())
            require(h.short.toInt() == offset)
            val total = h.short.toInt()
            require(total in 1..8192)
            val out = bytes ?: ByteArray(total).also { bytes = it }
            val count = page.size - header
            require(total == out.size && offset + count <= total)
            h.get(out,offset,count)
            offset += count
            return if (offset == total) out.decodeToString(throwOnInvalidSequence = true) else null
        }
    }
}
