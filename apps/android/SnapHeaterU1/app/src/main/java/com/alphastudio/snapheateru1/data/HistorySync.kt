package com.alphastudio.snapheateru1.data

import android.content.Context
import android.os.SystemClock
import com.alphastudio.snapheateru1.ble.SnapHeaterBleGattClient
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import org.json.JSONObject

class HistorySync(private val context: Context, private val store: TemperatureHistory) {
    private var recoveryBoot=""
    private var recoveryDevice=""
    private var recoveryEnd=0L
    /** At most two bounded requests. Call between control polls, not in a catch-up loop. */
    suspend fun step(address: String, device: String, reconnecting:Boolean): Boolean {
        val expected=store.cursor(device)
        suspend fun fetch(after: Long): Pair<JSONObject,Long> {
            val wall=System.currentTimeMillis()
            val started=SystemClock.elapsedRealtime()
            val json=if(address.startsWith("ble://"))
                JSONObject(SnapHeaterBleGattClient(context,address.removePrefix("ble://")).readHistory(after))
            else SnapHeaterApiClient(address,RestCredentials(context).get(address)).history(after)
            currentCoroutineContext().ensureActive()
            val elapsed=SystemClock.elapsedRealtime()-started
            return json to historyAnchor(wall,elapsed,json.getLong("now_s"))
        }
        val batch=fetchHistoryBatch(device,expected,::fetch)
        currentCoroutineContext().ensureActive()
        val page=batch.page
        if(recoveryBoot!=page.boot || recoveryDevice!=page.device) {
            recoveryBoot=page.boot; recoveryDevice=page.device; recoveryEnd=0
        }
        // Existing cursor plus a backlog. Exclude the newest (live) sample.
        // Do not classify the first multi-page import as a reconnection.
        if(expected.boot!=page.boot) recoveryEnd=-page.last
        if(recoveryEnd<0 && expected.sequence >= -recoveryEnd) recoveryEnd=0
        if(recoveryEnd>=0 && expected.boot==page.boot && expected.sequence>=recoveryEnd &&
            page.last-expected.sequence >= (if(reconnecting) 2 else 3))
            recoveryEnd=page.last-1
        store.ingest(page,expected,batch.anchor,recoveryEnd)
        return batch.page.next<batch.page.last
    }
}
