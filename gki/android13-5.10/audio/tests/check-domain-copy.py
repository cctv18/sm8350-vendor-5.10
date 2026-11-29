from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('static int audio_pdr_locator_callback(');z=s.index('static struct notifier_block audio_pdr_locator_nb',a)
pre=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#define AUDIO_PDR_DOMAIN_MAX 1
#define AUDIO_PDR_DOMAIN_ADSP 0
#define AUDIO_PDR_FRAMEWORK_DOWN 0
#define AUDIO_PDR_FRAMEWORK_UP 1
#define LOCATOR_DOWN 15
#define LOCATOR_UP 31
#define NOTIFY_OK 1
#define pr_debug(...) ((void)0)
#define pr_err(...) ((void)0)
#define IS_ERR_OR_NULL(p) (!(p))
#define WRITE_ONCE(a,b) ((a)=(b))
#define READ_ONCE(a) (a)
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
struct mutex{int x;};struct notifier_block{int x;};struct srcu_notifier_head{int x;};
struct servreg_loc_entry_v01{char name[65];unsigned int instance_id;unsigned char service_data_valid;unsigned int service_data;};
struct pd_qmi_client_data{char client_name[65],service_name[65];int total_domains,db_rev_count;struct servreg_loc_entry_v01*domain_list;};
static struct pd_qmi_client_data audio_pdr_services[1];
static struct servreg_loc_entry_v01 audio_pdr_domains[1];
static struct mutex audio_pdr_lock;static bool audio_pdr_ready;
static struct srcu_notifier_head audio_pdr_cb_list;
static unsigned long observed;
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static int srcu_notifier_call_chain(struct srcu_notifier_head*h,unsigned long s,void*d){observed=s;return 0;}
'''
main=r'''
int main(int argc,char**argv){
 struct servreg_loc_entry_v01 domain={.instance_id=74};strcpy(domain.name,"msm/adsp/audio_pd");
 struct pd_qmi_client_data data={.total_domains=1,.db_rev_count=7,.domain_list=&domain};
 audio_pdr_locator_callback(NULL,LOCATOR_UP,&data);
 domain.instance_id=0;strcpy(domain.name,"released");
 int owned=audio_pdr_services[0].domain_list!=&domain;
 printf("DOMAIN_COPY owned=%d id=%u path=%s ready=%d framework=%lu\n",owned,audio_pdr_services[0].domain_list->instance_id,audio_pdr_services[0].domain_list->name,audio_pdr_ready,observed);
 return !owned||audio_pdr_services[0].domain_list->instance_id!=74||strcmp(audio_pdr_services[0].domain_list->name,"msm/adsp/audio_pd")||observed!=AUDIO_PDR_FRAMEWORK_UP;
}
'''
(o/'copy.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'copy'),str(o/'copy.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'copy')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
