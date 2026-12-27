"""Exercise the production provider exchange with a simulated FluidU1 endpoint and clock."""
import unittest
import test_audit_regressions as audit
from test_audit_regressions import COMMON, function, source


class FluidProviderTests(unittest.TestCase):
    compile = audit.AuditRegressionTests.compile

    def test_native_round_trips_and_off_handshake(self):
        src = source("fluid_provider.c")
        self.compile(COMMON + r'''
#include <stdatomic.h>
#include "cJSON.h"
static int64_t now=1000000;
static int64_t esp_timer_get_time(void){return now;}
static shu1_settings_t settings;
static shu1_runtime_t runtime;
static shu1_control_snapshot_t control;
static uint32_t epoch;
static int cuts;
shu1_settings_t shu1_state_get_settings(void){return settings;}
shu1_runtime_t shu1_state_get_runtime(void){return runtime;}
shu1_control_guard_t shu1_control_guard_begin(void){return (shu1_control_guard_t){true};}
void shu1_control_guard_end(shu1_control_guard_t *g){}
void shu1_control_snapshot(shu1_control_snapshot_t *c){*c=control;}
void shu1_control_release_any(void){control.owner=SHU1_CONTROL_NONE;}
void shu1_settings_stop(shu1_settings_t *s){s->work_on=false;}
void shu1_state_update_settings_command(const shu1_settings_t *s){settings=*s; ++epoch;}
uint32_t shu1_state_command_epoch(void){return epoch;}
void shu1_heater_cut_power(void){++cuts;}
void shu1_safety_wake(void){}
bool shu1_control_start_allowed(void){return true;}
bool shu1_control_outputs_busy(void){return false;}
void shu1_fluid_deadline_set(int64_t d){}
shu1_control_result_t shu1_control_claim(shu1_control_source_t s,bool take,uint32_t rev,char *id){
    control.owner=s; return SHU1_CONTROL_OK;
}
''' + src[src.index("typedef struct"):src.index("esp_err_t shu1_fluid_pair")] +
        src[src.index("static void off_owned"):src.index("static cJSON *post")] + r'''
static double requested;
static int command_revision, skew;
static bool lose;
static const char *sid="0123456789abcdef0123456789abcdef";
static cJSON *post(const char *body){
    cJSON *wire=cJSON_Parse(body);assert(wire);
    int echo=cJSON_GetObjectItem(wire,"sequence")->valueint;
    cJSON_Delete(wire);
    if(lose) return NULL;
    cJSON *json=cJSON_CreateObject(), *r=cJSON_AddObjectToObject(json,"result");
    cJSON_AddNumberToObject(r,"version",1); cJSON_AddStringToObject(r,"session",sid);
    cJSON_AddNumberToObject(r,"revision",command_revision); cJSON_AddNumberToObject(r,"sequence",echo+skew);
    cJSON_AddNumberToObject(r,"lease_ms",3000); cJSON_AddNumberToObject(r,"target",requested);
    return json;
}
''' + function("fluid_provider.c","static double integer(") + function("fluid_provider.c","static void exchange(") + r'''
int main(void){
    runtime.last_sensor_ms=1000;runtime.zero_cross_signal_present=true;
    runtime.chamber_sensor_status=runtime.ptc_sensor_status=SHU1_SENSOR_OK;
    requested=45; exchange(); assert(!armed && !settings.work_on);
    requested=0; exchange(); assert(armed && !settings.work_on);
    requested=45; ++command_revision; exchange();
    assert(settings.work_on && settings.target_temp_c==45 && control.owner==SHU1_CONTROL_FLUID);
    lose=true; exchange(); assert(!armed && !settings.work_on && cuts==1);
    lose=false; exchange(); assert(!settings.work_on);
    requested=0; ++command_revision; exchange(); assert(armed);
    requested=46.5; ++command_revision; exchange(); assert(!armed && !settings.work_on);
    requested=0; ++command_revision; exchange();
    requested=46; ++command_revision; skew=1; exchange(); assert(!armed && !settings.work_on);
    skew=0; requested=0; ++command_revision; exchange();
    control.owner=SHU1_CONTROL_LOCAL_JOB; settings.work_on=true; settings.target_temp_c=33;
    requested=47; ++command_revision; exchange();
    assert(!armed && settings.work_on && settings.target_temp_c==33 && cuts==1);
    return 0;
}
''', json=True)
