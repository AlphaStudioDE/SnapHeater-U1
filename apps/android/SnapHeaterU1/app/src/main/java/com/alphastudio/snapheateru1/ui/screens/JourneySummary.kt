package com.alphastudio.snapheateru1.ui.screens

import com.alphastudio.snapheateru1.data.TemperaturePoint
import kotlin.math.abs

internal data class JourneySummary(val transitions:List<TemperaturePoint>,val reachedAt:Long?,
    val observedMs:Long,val inBandMs:Long,val missing:Boolean,val coveredMs:Long,val spanMs:Long)

internal fun summarizeJourney(points:List<TemperaturePoint>):JourneySummary {
    val transitions=mutableListOf<TemperaturePoint>()
    var observed=0L; var stable=0L; var missing=false
    var reached:Long?=null
    var covered=0L
    for((i,p) in points.withIndex()) {
        val prev=points.getOrNull(i-1)
        if(prev?.journey!=p.journey) transitions+=p
        val t=p.target; val c=p.chamber
        val phase=(p.journey and 15).toInt()
        if(reached==null && phase in 1..2 && t!=null && t>0 && c!=null && c>=t) reached=p.time
        if(phase==8 || c==null) missing=true
        if(prev==null) continue
        val dt=p.time-prev.time
        if(prev.sequence+1!=p.sequence || dt !in 1..15000 || prev.segment!=p.segment) { missing=true; continue }
        if(c!=null && prev.chamber!=null && phase!=8 && (prev.journey and 15)!=8L) covered+=dt
        if(phase!=2 || prev.journey!=p.journey || t==null || t<=0 || prev.target!=t || c==null || prev.chamber==null) continue
        observed+=dt
        if(abs(c-t)<=2 && abs(prev.chamber-t)<=2) stable+=dt
    }
    val span=if(points.isEmpty()) 0L else points.last().time-points.first().time
    return JourneySummary(transitions,reached,observed,stable,missing,covered,span)
}
