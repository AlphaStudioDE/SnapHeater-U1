/*
 * SnapHeater U1 — Copyright (c) 2026 Damian Borkowski — SPDX-License-Identifier: MIT
 */
package com.alphastudio.snapheateru1.ui.screens

import androidx.compose.material.icons.outlined.*
import androidx.compose.material.icons.automirrored.outlined.ArrowBack
import com.alphastudio.snapheateru1.ui.components.ActionLabel
import com.alphastudio.snapheateru1.ui.components.actionIcon
import androidx.compose.material.icons.Icons

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.alphastudio.snapheateru1.R
import com.alphastudio.snapheateru1.model.HeaterSnapshot
import com.alphastudio.snapheateru1.model.AppMode
import com.alphastudio.snapheateru1.ui.labelRes
import com.alphastudio.snapheateru1.ui.components.ScreenColumn

@Composable
fun DashboardScreen(
    snapshot: HeaterSnapshot,
    telemetryFresh: Boolean = false,
    onStart: () -> Unit = {},
    onSafeStop: () -> Unit = {},
    onPause: () -> Unit = {},
    pauseEnabled: Boolean = false,
    stopPending: Boolean = false,
    clearPending: Boolean = false,
    clearEnabled: Boolean = false,
    clearMessage: String = "",
    onClearFault: () -> Unit = {},
) {
    val stopped = snapshot.mode == AppMode.SafeStop
    ScreenColumn {
        Text(stringResource(R.string.daily_title), style = MaterialTheme.typography.headlineMedium,
            fontWeight = FontWeight.Bold)
        Text(stringResource(R.string.daily_intro), color = MaterialTheme.colorScheme.onSurfaceVariant)
        if (snapshot.faultLatched || snapshot.faultInhibited || clearMessage.isNotBlank()) {
            Card(modifier=Modifier.fillMaxWidth()) {
                Column(Modifier.padding(20.dp),verticalArrangement=Arrangement.spacedBy(10.dp)) {
                    if(snapshot.faultLatched || snapshot.faultInhibited) {
                        Text(stringResource(R.string.fault_clear_title),fontWeight=FontWeight.Bold)
                        Text(stringResource(R.string.fault_clear_intro))
                        Text(snapshot.faultReason)
                        val reason=when(snapshot.faultClearBlockReason) {
                            "inhibited" -> R.string.fault_clear_inhibited
                            "sensors" -> R.string.fault_clear_sensors
                            "temperature" -> R.string.fault_clear_temperature
                            "zero_cross" -> R.string.fault_clear_zc
                            "busy" -> R.string.fault_clear_busy
                            else -> null
                        }
                        if(reason!=null) Text(stringResource(reason))
                        Button(onClick=onClearFault,enabled=telemetryFresh && clearEnabled &&
                            snapshot.faultClearSupported && !snapshot.faultInhibited && !clearPending,
                            modifier=Modifier.fillMaxWidth()) {
                            ActionLabel(Icons.Outlined.RestartAlt,stringResource(
                                if(clearPending) R.string.fault_clear_pending else R.string.fault_clear_action))
                        }
                    }
                    if(clearMessage.isNotBlank()) Text(clearMessage)
                }
            }
        }
        Card(shape = RoundedCornerShape(24.dp), modifier = Modifier.fillMaxWidth()) {
            Column(Modifier.padding(24.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Text(stringResource(R.string.dashboard_chamber), style = MaterialTheme.typography.labelLarge)
                Text(if (telemetryFresh) "${snapshot.chamberC} °C" else "— °C",
                    fontSize = 64.sp, fontWeight = FontWeight.Bold)
                if (telemetryFresh && !stopped && !stopPending) {
                    if (snapshot.effectiveTargetC > 0) Text(stringResource(R.string.modes_target, snapshot.effectiveTargetC),
                        color = MaterialTheme.colorScheme.primary)
                    if (snapshot.mode == AppMode.Tempering && snapshot.effectiveTargetC > 0) {
                        Text(stringResource(R.string.ramp_start_target, snapshot.targetC),
                            style = MaterialTheme.typography.bodyMedium)
                    }
                }
                HorizontalDivider()
                if (stopPending) {
                    Text(stringResource(R.string.heating_stopping), style = MaterialTheme.typography.titleLarge)
                } else if (telemetryFresh) {
                    Text(stringResource(if (snapshot.paused) R.string.job_paused else snapshot.mode.labelRes()), style = MaterialTheme.typography.titleLarge)
                    Text(stringResource(if (snapshot.fanOn && stopped) R.string.heating_cooling
                        else if (snapshot.fanOn) R.string.daily_fan_on else R.string.daily_fan_off),
                        color = MaterialTheme.colorScheme.onSurfaceVariant)
                } else Text(stringResource(R.string.daily_connection_warning))
            }
        }
        if (telemetryFresh && snapshot.sensorIdentityCandidate in 2..3) {
            Text(stringResource(sensorObservation(snapshot.sensorIdentityCandidate)),
                color=MaterialTheme.colorScheme.error, style=MaterialTheme.typography.bodyMedium)
        }
        if (!snapshot.heaterOutputBuildEnabled) {
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
                Column(Modifier.fillMaxWidth().padding(20.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(stringResource(R.string.daily_blocked), fontWeight = FontWeight.Bold)
                    Text(stringResource(if (!snapshot.heaterOutputBuildEnabled)
                        R.string.modes_block_build else R.string.modes_block_latch))
                }
            }
        }
        Button(onClick = onStart, modifier = Modifier.fillMaxWidth().heightIn(min = 56.dp)) {
            ActionLabel(Icons.Outlined.Widgets, stringResource(R.string.daily_choose))
        }
        OutlinedButton(onClick = onPause, enabled = pauseEnabled && !stopped,
            modifier = Modifier.fillMaxWidth().heightIn(min = 52.dp)) {
            ActionLabel(if (snapshot.paused) Icons.Outlined.PlayArrow else Icons.Outlined.Pause,
                stringResource(if (snapshot.paused) R.string.job_resume else R.string.job_pause))
        }
        OutlinedButton(onClick = onSafeStop, modifier = Modifier.fillMaxWidth().heightIn(min = 52.dp)) {
            ActionLabel(Icons.Outlined.PowerSettingsNew, stringResource(R.string.daily_stop))
        }
        Text(stringResource(R.string.daily_cooling_note), style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}
