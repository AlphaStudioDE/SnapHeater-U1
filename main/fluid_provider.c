/* FluidU1 DIY chamber SDK v1 provider. All HTTP I/O is outside the policy guard. */
#include "fluid_provider.h"
#include "app_state.h"
#include "control_lease.h"
#include "settings_store.h"
#include "heater.h"
#include "safety.h"
#include "esp_http_client.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include "cJSON.h"
#include "json_guard.h"
#include "freertos/task.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>

typedef struct { char token[65], host[64]; int port; } pairing_t;
static pairing_t peer;
static char key[129], boot[33], session[33];
static double revision=-1, sequence;
static int last_target;
static int64_t deadline;
static uint32_t handled_epoch;
static bool armed;
static atomic_bool reconfigured;
void shu1_fluid_suspend_until_restart(void) { atomic_store(&reconfigured,true); }
static const char *fault="awaiting_off";
static bool hex(const char *s,size_t n) {
    return s && strlen(s)==n && strspn(s,"0123456789abcdef")==n;
}
esp_err_t shu1_fluid_pair(const char *token) {
    pairing_t pair={0};
    if(*token) {
        shu1_device_config_t cfg;
        if(!hex(token,64) || shu1_settings_store_load_device_config(&cfg)!=ESP_OK ||
           !cfg.moonraker_host[0]) return ESP_ERR_INVALID_ARG;
        snprintf(pair.host,sizeof(pair.host),"%s",cfg.moonraker_host);
        pair.port=cfg.moonraker_port; memcpy(pair.token,token,65);
    }
    nvs_handle_t h;
    esp_err_t err=nvs_open("app_nvs",NVS_READWRITE,&h);
    if(err!=ESP_OK) return err;
    err=*token?nvs_set_blob(h,"fluid_pair",&pair,sizeof(pair)):nvs_erase_key(h,"fluid_pair");
    if(err==ESP_ERR_NVS_NOT_FOUND) err=ESP_OK;
    if(err==ESP_OK) err=nvs_commit(h);
    nvs_close(h);
    if(err==ESP_OK) atomic_store(&reconfigured,true);
    return err;
}
static void off_owned(void) {
    shu1_control_snapshot_t ctl; shu1_control_snapshot(&ctl);
    if(ctl.owner==SHU1_CONTROL_FLUID) {
        shu1_heater_cut_power();
        shu1_settings_t st=shu1_state_get_settings();
        shu1_settings_stop(&st); shu1_state_update_settings_command(&st);
        shu1_control_release_any(); shu1_safety_wake();
    }
}
static void reject(void) { off_owned(); armed=false; fault="awaiting_off"; }

static bool can_report(const shu1_runtime_t *r) {
    int64_t age=esp_timer_get_time()/1000-r->last_sensor_ms;
    return r->last_sensor_ms>0 && age>=0 && age<=1500 &&
        r->chamber_sensor_status==SHU1_SENSOR_OK && r->ptc_sensor_status==SHU1_SENSOR_OK &&
        isfinite(r->chamber_instant_temp_c) && isfinite(r->ptc_instant_temp_c);
}
static cJSON *post(const char *body) {
    char url[160], reply[2049];
    snprintf(url,sizeof(url),"http://%s:%d/printer/fluid_chamber/provider",peer.host,peer.port);
    esp_http_client_config_t config={.url=url,.method=HTTP_METHOD_POST,.timeout_ms=850,
        .disable_auto_redirect=true};
    esp_http_client_handle_t h=esp_http_client_init(&config);
    if(!h) return NULL;
    int len=strlen(body), used=0; cJSON *json=NULL;
    if(esp_http_client_set_header(h,"Content-Type","application/json")!=ESP_OK ||
       (key[0] && esp_http_client_set_header(h,"X-Api-Key",key)!=ESP_OK) ||
       esp_http_client_open(h,len)!=ESP_OK || esp_http_client_write(h,body,len)!=len) goto done;
    if(esp_http_client_fetch_headers(h)<0 || esp_http_client_get_status_code(h)!=200) goto done;
    const int64_t read_until=esp_timer_get_time()+850000;
    while(used<2048 && esp_timer_get_time()<read_until) {
        int n=esp_http_client_read(h,reply+used,2048-used);
        if(n<0) goto done;
        if(!n) break;
        used+=n;
    }
    if(used<2048 && !memchr(reply,0,used) && esp_http_client_is_complete_data_received(h)) {
        reply[used]=0; json=shu1_json_parse(reply);
    }
done:
    esp_http_client_cleanup(h); return json;
}
static double integer(cJSON *r,const char *k,double max) {
    cJSON *v=cJSON_GetObjectItemCaseSensitive(r,k);
    if(!cJSON_IsNumber(v) || !(v->valuedouble>=0 && v->valuedouble<=max) ||
       floor(v->valuedouble)!=v->valuedouble) return -1;
    return v->valuedouble;
}
static void exchange(void) {
    uint32_t epoch;
    int applied;
    char temp[32]="null", body[512], rev[24]="null";
    {
        SHU1_CONTROL_GUARD(guard);
        shu1_runtime_t rt=shu1_state_get_runtime(); shu1_settings_t st=shu1_state_get_settings();
        shu1_control_snapshot_t ctl; shu1_control_snapshot(&ctl);
        epoch=shu1_state_command_epoch();
        if(armed && (epoch!=handled_epoch || esp_timer_get_time()>=deadline ||
           (last_target && (ctl.owner!=SHU1_CONTROL_FLUID || !st.work_on || st.user_paused ||
            st.target_temp_c!=last_target)))) { reject(); epoch=shu1_state_command_epoch(); }
        applied=st.work_on?rt.heater_effective_target_c:0;
        bool healthy=can_report(&rt);
        if(healthy) snprintf(temp,sizeof(temp),"%.2f",(double)rt.chamber_instant_temp_c);
        const char *status=(!healthy || !shu1_control_start_allowed() || !rt.zero_cross_signal_present ||
            rt.heater_fault!=SHU1_HEATER_OK || (!st.work_on && rt.heater_output_on))?"local_interlock":
            ((ctl.owner!=SHU1_CONTROL_NONE && ctl.owner!=SHU1_CONTROL_FLUID) ||
             st.symbiont_mode_enabled || st.scheduled_preheat_enabled || (st.work_on && ctl.owner!=SHU1_CONTROL_FLUID))?"local_busy":fault;
        if(revision>=0) snprintf(rev,sizeof(rev),"%.0f",revision);
        snprintf(body,sizeof(body),"{\"version\":1,\"token\":\"%s\",\"boot\":\"%s\",\"sequence\":%.0f,\"session\":\"%s\",\"revision\":%s,\"applied\":%d,\"temperature\":%s,\"fault\":\"%s\"}",
                 peer.token,boot,++sequence,session,rev,applied,temp,status);
    }
    int64_t sent=esp_timer_get_time();
    cJSON *response=post(body), *r=cJSON_GetObjectItemCaseSensitive(response,"result");
    const char *sid=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(r,"session"));
    double seq=integer(r,"sequence",9007199254740991.), revno=integer(r,"revision",9007199254740991.);
    int ttl=(int)integer(r,"lease_ms",10000), target=(int)integer(r,"target",SHU1_VALIDATION_MAX_TARGET_C);
    {
        SHU1_CONTROL_GUARD(guard);
        int64_t now=esp_timer_get_time();
        bool same=hex(sid,32) && !strcmp(sid,session);
        bool valid=hex(sid,32) && integer(r,"version",1)==1 && seq==sequence && revno>=0 &&
            ttl>=2000 && target>=0 && now<sent+(int64_t)ttl*1000-SHU1_CONTROL_PERIOD_MS*1000 &&
            !(same && (revno<revision || (revno==revision && target!=last_target))) &&
            !atomic_load(&reconfigured);
        shu1_settings_t st=shu1_state_get_settings(); shu1_runtime_t rt=shu1_state_get_runtime();
        shu1_control_snapshot_t ctl; shu1_control_snapshot(&ctl);
        if(valid && target>0) {
            if(target>CONFIG_SHU1_MAX_TARGET_TEMP_C) valid=false;
            valid=valid && same && armed && now<deadline && epoch==handled_epoch && epoch==shu1_state_command_epoch() &&
                shu1_control_start_allowed() && can_report(&rt) && rt.zero_cross_signal_present &&
                rt.heater_fault==SHU1_HEATER_OK && !st.symbiont_mode_enabled && !st.scheduled_preheat_enabled &&
                (last_target ? ctl.owner==SHU1_CONTROL_FLUID && st.work_on && !st.user_paused :
                               ctl.owner==SHU1_CONTROL_NONE && !st.work_on && !shu1_control_outputs_busy());
            if(valid && target!=last_target) {
                valid=shu1_control_claim(SHU1_CONTROL_FLUID,false,ctl.revision,NULL)==SHU1_CONTROL_OK;
                if(valid) {
                    if(!last_target) shu1_settings_stop(&st);
                    st.work_on=true; st.fluid_job=true; st.work_mode=SHU1_MODE_POWER_ON; st.target_temp_c=target;
                    shu1_state_update_settings_command(&st); shu1_safety_wake();
                }
            }
        }
        if(!valid) reject();
        else {
            if(!target) off_owned();
            snprintf(session,sizeof(session),"%s",sid);
            revision=revno; last_target=target; fault=""; armed=true;
            handled_epoch=shu1_state_command_epoch();
            deadline=sent+(int64_t)ttl*1000-SHU1_CONTROL_PERIOD_MS*1000;
            shu1_fluid_deadline_set(deadline);
        }
    }
    cJSON_Delete(response);
}
static void task(void *unused) {
    while(!atomic_load(&reconfigured)) {
        exchange(); vTaskDelay(pdMS_TO_TICKS(700));
    }
    { SHU1_CONTROL_GUARD(guard); reject(); }
    vTaskDelete(NULL);
}
esp_err_t shu1_fluid_start(void) {
    nvs_handle_t h;
    if(nvs_open("app_nvs",NVS_READONLY,&h)!=ESP_OK) return ESP_OK;
    size_t size=sizeof(peer);
    esp_err_t err=nvs_get_blob(h,"fluid_pair",&peer,&size); nvs_close(h);
    if(err==ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    shu1_device_config_t cfg;
    if(err!=ESP_OK || size!=sizeof(peer) || peer.token[64] || !hex(peer.token,64) ||
       !memchr(peer.host,0,sizeof(peer.host)) || shu1_settings_store_load_device_config(&cfg)!=ESP_OK ||
       strcmp(cfg.moonraker_host,peer.host) || cfg.moonraker_port!=peer.port) return ESP_ERR_INVALID_STATE;
    snprintf(key,sizeof(key),"%s",cfg.moonraker_api_key);
    unsigned char entropy[16]; esp_fill_random(entropy,sizeof(entropy));
    for(unsigned i=0;i<16;i++) snprintf(boot+i*2,3,"%02x",entropy[i]);
    return xTaskCreate(task,"fluid_provider",12288,NULL,3,NULL)==pdPASS?ESP_OK:ESP_ERR_NO_MEM;
}
