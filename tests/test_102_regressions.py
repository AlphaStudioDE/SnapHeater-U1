'''Exercise the actual 1.0.2 transport helpers offline, including STOP interleavings.'''
import unittest
import test_audit_regressions as audit


class TransportTests(unittest.TestCase):
    compile = audit.AuditRegressionTests.compile

    def test_fragment_boundaries_pages_and_stop(self):
        fragments = "\n".join(audit.function("ble_control.c", signature) for signature in (
            "static void clear_transfer(", "static int prepare_page(", "static int transfer_write("))
        self.compile(audit.COMMON + r'''
#include "ble_frames.h"
#include "cJSON.h"
#define BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN 1
#define BLE_ATT_ERR_INSUFFICIENT_RES 2
#define BLE_ATT_ERR_UNLIKELY 3
static shu1_assembly_t assembly;
static char *snapshot, basic[256];
static uint8_t frame[512];
static unsigned frame_size, read_id, read_kind, read_after, next_offset;
static int mtu, calls, stops, builds;
static unsigned ble_att_mtu(uint16_t conn) {return mtu;}
struct mbuf {unsigned len; uint8_t data[513];};
struct ble_gatt_access_ctxt {struct mbuf *om;};
#define OS_MBUF_PKTLEN(x) ((x)->len)
static int ble_hs_mbuf_to_flat(struct mbuf *m,void *b,int n,void *out) {memcpy(b,m->data,n);return 0;}
static int dispatch_command(char *p, int n) {
    assert(p[n]==0);
    if(!strcmp(p,"{\"safe_stop\":true}")) ++stops;
    else {for(int i=0;i<n;i++) assert(p[i]=='x'); ++calls;}
    return 0;
}
static cJSON *shu1_recorder_page(unsigned after){return NULL;}
static cJSON *shu1_event_notifications(void){return NULL;}
static void build_status_json(char *buf,size_t len,bool diag) {
    ++builds;
    assert(len>=4096);
    memset(buf,'a'+builds,4095); buf[4095]=0;
}
''' + fragments + r'''
int main(void) {
    struct mbuf pkt={0};
    struct ble_gatt_access_ctxt ctx={&pkt};
    uint8_t *p=pkt.data;
    const int mtus[]={23,64,185,256,512,517}, lengths[]={511,512,513,616,1024};
    for (int i=0;i<6;i++) {
        mtu=mtus[i];
        for (int j=0;j<5;j++) {
            calls=0;
            int n=lengths[j];
            memset(p,'x',513);
            p[0]=SHU1_FRAME_MAGIC;p[1]=0;shu1_put16(p+2,65535);shu1_put16(p+6,n);
            int k=0;
            while(k<n) {
                int chunk=mtu-3<512?mtu-3:512;
                pkt.len=n-k+8<chunk?n-k+8:chunk;
                shu1_put16(p+4,k);
                assert(!transfer_write(1,&ctx,true));
                k+=pkt.len-8;
                assert(calls==(k==n));
            }
            assert(transfer_write(1,&ctx,true)!=0 && calls==1); // duplicate tail
        }
        pkt.len=12;
        memset(p,0,12); p[0]=SHU1_FRAME_MAGIC;p[1]=1;shu1_put16(p+2,12);
        builds=0;
        for(unsigned k=0;k<4095;) {
            shu1_put16(p+4,k);
            assert(!transfer_write(1,&ctx,true) && builds==1);
            assert(frame_size>8 && frame_size<=512 && frame_size<=mtu-2);
            assert(shu1_get16(frame+4)==k && shu1_get16(frame+6)==4095);
            for(unsigned m=8;m<frame_size;m++) assert(frame[m]=='b');
            k+=frame_size-8;
            shu1_put16(p+6,4095);
            if(k<4095 && k>frame_size-8) {
                assert(transfer_write(1,&ctx,true)!=0 && !frame_size); // no skipped page
                shu1_put16(p+4,k);shu1_put16(p+2,13);
                assert(transfer_write(1,&ctx,true)!=0);
                shu1_put16(p+2,12);
            }
        }
        clear_transfer();
    }
    memset(p,'x',513);
    p[0]=SHU1_FRAME_MAGIC;p[1]=0;shu1_put16(p+2,42);shu1_put16(p+4,0);shu1_put16(p+6,1024);
    pkt.len=513; assert(transfer_write(1,&ctx,true)!=0);
    pkt.len=512; calls=0;assert(!transfer_write(1,&ctx,true) && !calls);
    const char stop[]="{\"safe_stop\":true}";
    memcpy(p,stop,sizeof(stop));pkt.len=strlen(stop);
    assert(!transfer_write(1,&ctx,false) && stops==1 && !calls);
    p[0]=SHU1_FRAME_MAGIC;p[1]=0;shu1_put16(p+2,42);shu1_put16(p+4,504);shu1_put16(p+6,1024);
    pkt.len=512;assert(transfer_write(1,&ctx,true)!=0 && !calls);
    shu1_put16(p+4,0);shu1_put16(p+6,1025);assert(transfer_write(1,&ctx,true)!=0);
    return 0;
}
''', json=True)

    def test_both_channels_share_authorization_and_drying_bounds(self):
        self.compile(audit.COMMON + r'''
#include "transport_policy.h"
#include "control_lease.c"
int64_t test_now_us=1000000;
int main(void) {
    assert(shu1_control_lease_init()==ESP_OK);
    for (int source=SHU1_CONTROL_REST;source<=SHU1_CONTROL_BLE;source++) {
        char lease[SHU1_LEASE_ID_LEN+1]={0};
        shu1_settings_t settings={.work_on=true,.fluid_job=true};
        assert(shu1_control_claim(SHU1_CONTROL_FLUID,true,SHU1_CONTROL_REVISION_ANY,NULL)==SHU1_CONTROL_OK);
        shu1_fluid_deadline_set(2000000);
        shu1_control_snapshot_t ctl;
        shu1_control_snapshot(&ctl);
        cJSON *pref=cJSON_Parse("{\"takeover\":true,\"virtual_door_detection_enabled\":true}");
        cJSON_AddNumberToObject(pref,"expected_revision",ctl.revision);
        assert(shu1_preference_only(pref));
        assert(shu1_admit_command(pref,source,&settings,true,true,lease,NULL)==SHU1_CONTROL_OK);
        assert(shu1_admit_command(pref,source,&settings,true,true,lease,NULL)==SHU1_CONTROL_STALE);
        shu1_control_snapshot(&ctl);
        assert(!lease[0] && ctl.owner==SHU1_CONTROL_FLUID && shu1_fluid_deadline_expired(2000000));
        cJSON_AddNumberToObject(pref,"set_temp",45);
        assert(!shu1_preference_only(pref));
        assert(shu1_admit_command(pref,source,&settings,true,false,lease,NULL)==SHU1_CONTROL_BUSY);
        cJSON_Delete(pref);
        cJSON *start=cJSON_Parse("{\"takeover\":true,\"work_on\":true,\"work_mode\":2}");
        assert(shu1_admit_command(start,source,&settings,true,false,lease,NULL)==SHU1_CONTROL_STALE);
        cJSON_AddNumberToObject(start,"expected_revision",ctl.revision);
        assert(shu1_admit_command(start,source,&settings,true,false,lease,NULL)==SHU1_CONTROL_OK);
        assert(lease[0]);
        shu1_control_release_any();
        assert(shu1_admit_command(start,source,&settings,false,false,lease,NULL)==SHU1_CONTROL_STALE);
        cJSON_Delete(start);
    }
    for (int source=SHU1_CONTROL_REST;source<=SHU1_CONTROL_BLE;source++) {
        char lease[SHU1_LEASE_ID_LEN+1]={0};
        shu1_settings_t schedule={.scheduled_preheat_enabled=true};
        cJSON *job=cJSON_Parse("{\"scheduled_preheat_enabled\":true}");
        assert(shu1_admit_command(job,source,&schedule,false,false,lease,NULL)==SHU1_CONTROL_STALE);
        shu1_control_snapshot_t ctl;
        shu1_control_snapshot(&ctl);
        cJSON_AddNumberToObject(job,"expected_revision",ctl.revision);
        assert(shu1_admit_command(job,source,&schedule,false,false,lease,NULL)==SHU1_CONTROL_OK);
        shu1_control_snapshot(&ctl);
        assert(ctl.owner==source && ctl.lease_active && lease[0]);
        shu1_control_release_any();
        cJSON_Delete(job);
    }
    for(int temp=30;temp<=56;temp++) {
        shu1_settings_t d={.work_on=true,.work_mode=SHU1_MODE_DRYING,.drying_running=true,
            .drying_end_ms=1000,.drying_mode=SHU1_DRYING_CUSTOM,.custom_temp_c=temp,.target_temp_c=temp};
        cJSON *j=cJSON_Parse("{\"work_on\":true,\"work_mode\":3}");
        cJSON_AddNumberToObject(j,"set_temp",temp);
        assert(!shu1_job_consistent(&d,j));
        cJSON *custom=cJSON_AddNumberToObject(j,"custom_temp",temp);
        assert(shu1_job_consistent(&d,j)==(temp>=40 && temp<=55));
        cJSON_SetNumberValue(custom,temp+1);
        assert(!shu1_job_consistent(&d,j));
        cJSON_Delete(j);
    }
    return 0;
}
''',json=True)

    def test_pending_boot_checks_live_controller_and_required_services(self):
        boot = audit.source("app_main.c")
        gate = boot[boot.index("    const esp_partition_t *running ="):boot.index("    ret = shu1_wifi_start()")]
        self.compile(audit.COMMON + r'''
#define ESP_ERR_NOT_FOUND 404
#define ESP_FAIL -1
typedef int esp_partition_t;
typedef int esp_ota_img_states_t;
enum {ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID,
      ESP_OTA_IMG_INVALID, ESP_OTA_IMG_ABORTED, ESP_OTA_IMG_UNDEFINED};
static int fault, state, marks, slot;
static bool inhibited, result, closed;
static const esp_partition_t *esp_ota_get_running_partition(void) {return fault==1?NULL:&slot;}
static int esp_ota_get_state_partition(const esp_partition_t *p,int *s) {
    *s=state;
    return fault==2?ESP_FAIL:ESP_OK;
}
static bool shu1_safety_latch_is_inhibited(void) {return fault==3;}
static bool shu1_safety_wait_diagnostics(int ms) {assert(ms>0);return fault!=4;}
static bool shu1_safety_healthy(void) {return fault!=5;}
static int esp_ota_mark_app_valid_cancel_rollback(void) {marks++;return fault==6?ESP_FAIL:ESP_OK;}
static void shu1_safety_latch_inhibit(void) {inhibited=true;}
static void shu1_safety_set_boot_verified(bool value) {result=value;}
void shu1_control_boot_pending(bool v) {closed=!v;}
static void verify(void) {
    bool nvs_ready=fault!=7, panel_ok=fault!=8, ble_ok=fault!=9, recorder_ok=fault!=10;
    int latch_err=fault==11?ESP_FAIL:ESP_OK,ntc_err=fault==12?ESP_FAIL:ESP_OK;
''' + gate + r'''
}
int main(void) {
    for(state=0;state<=ESP_OTA_IMG_ABORTED;state++) for(fault=0;fault<=12;fault++) {
        inhibited=closed=result=false;marks=0;
        verify();
        assert(closed);
        if(state==ESP_OTA_IMG_NEW || state==ESP_OTA_IMG_PENDING_VERIFY) {
            assert(result==(fault==0) && inhibited==(fault!=0));
            assert(marks==(fault==0 || fault==6));
        } else {
            assert(!marks);
            if(state==ESP_OTA_IMG_INVALID || state==ESP_OTA_IMG_ABORTED) assert(!result && inhibited);
            if(state==ESP_OTA_IMG_VALID && !fault) assert(result && !inhibited);
        }
    }
    return 0;
}
''')

    def test_current_guides_resolve_and_identify_same_software(self):
        from pathlib import Path
        import re
        root = Path(__file__).resolve().parents[1]
        version = re.search(r'#define SHU1_FW_VERSION\s+"([^"]+)"', audit.source("app_config.h"))[1]
        app = (root/"apps/android/SnapHeaterU1/app/build.gradle.kts").read_text(encoding="utf-8")
        self.assertIn(f'else "{version}"', app)
        for file in ("README.md", "docs/README.md", "docs/README_PL.md", "docs/TESTER_BUILD.md",
                     "docs/APP_CONTROL_CONTRACT.md", f"docs/INSTALL_{version}.md",
                     f"docs/RELEASE_{version}.md", "docs/SAFETY_STATUS.md", "docs/TESTING.md"):
            document = root / file
            text = document.read_text(encoding="utf-8")
            self.assertIn(version, text, file)
            for url in re.findall(r"\]\(([^)#\s]+)", text):
                if ":" not in url:
                    self.assertTrue((document.parent/url).exists(), (file,url))

    def test_panel_dispatch_cuts_ssr_before_recording_or_reporting(self):
        stop = audit.function("physical_controls.c","static void stop_all_user_cycles(")
        press = audit.function("physical_controls.c","static void handle_button_event(")
        self.compile(audit.COMMON + r'''
typedef struct {int id;} shu1_button_t;
static shu1_panel_status_t view;
static bool on, latched;
static int telemetry, releases, clears, cuts;
shu1_control_guard_t shu1_control_guard_begin(void) {return (shu1_control_guard_t){0};}
void shu1_control_guard_end(shu1_control_guard_t *guard) {}
shu1_panel_status_t shu1_panel_status(void) {return view;}
void shu1_panel_button(int id) {assert(!on);++telemetry;}
void shu1_heater_cut_power(void) {on=false;++cuts;}
shu1_settings_t shu1_state_get_settings(void) {assert(!on);return (shu1_settings_t){.work_on=true};}
void shu1_settings_stop(shu1_settings_t *s) {s->work_on=false;}
void shu1_state_update_settings_command(const shu1_settings_t *s) {assert(!on && !s->work_on);}
void shu1_control_release_any(void) {assert(!on);++releases;}
static void shu1_safety_wake(void) {assert(!on);}
static bool shu1_safety_latch_is_set(void) {assert(!on);return latched;}
static void shu1_safety_latch_request_clear(void) {assert(!on);++clears;}
static void shu1_safety_latch_trip_volatile(int fault) {assert(!on && fault==SHU1_HEATER_PANIC_OFF);}
static void start_manual_mode(void) {assert(0);}
static void start_auto_mode(void) {assert(0);}
static void start_dry_mode(void) {assert(0);}
static void acknowledge_notifications(void) {assert(0);}
static void set_notification(int level, const char *code, const char *message) {assert(!on);}
static void shu1_event_log_add(const char *level, const char *code, const char *message) {assert(!on);}
''' + stop + "\n" + press + r'''
int main(void) {
    for(int id=SHU1_PHYS_BTN_POWER;id<=SHU1_PHYS_BTN_DRY;id++){
        shu1_button_t button={.id=id};
        view.active=true;
        view.mode=id==SHU1_PHYS_BTN_DRY?SHU1_MODE_DRYING:
                  id==SHU1_PHYS_BTN_ON?SHU1_MODE_POWER_ON:SHU1_MODE_AUTO;
        for(int pass=0;pass<3;pass++){
            latched=pass==2;
            on=true;
            handle_button_event(&button,pass!=0);
            assert(!on);
        }
    }
    assert(cuts==12 && releases==12 && telemetry==12 && clears==1);
    return 0;
}
''')
