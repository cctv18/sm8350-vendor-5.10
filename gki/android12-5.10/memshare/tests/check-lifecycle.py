from pathlib import Path
import subprocess,sys
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
def fn(name):
    a=s.index('static ',s.index(name)-30);z=s.index('{',s.index(name));d=1;i=z+1
    while d:
        d+=(s[i]=='{')-(s[i]=='}');i+=1
    return s[a:i]
def st(name):
    a=s.index('struct '+name+' {');z=s.index('};',a)+2
    return s[a:z]
preamble=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#define MAX_CLIENTS 10
#define GFP_KERNEL 0
#define DHMS_MEM_PROC_MPSS_V01 0
#define MEMSHARE_GUARD_BYTES 4096
#define VMID_MSS_MSA 1
#define VMID_HLOS 0
#define PERM_READ 1
#define PERM_WRITE 2
#define PERM_EXEC 4
#define SUBSYS_BEFORE_SHUTDOWN 0
#define SUBSYS_AFTER_SHUTDOWN 1
#define SUBSYS_BEFORE_POWERUP 2
#define SUBSYS_AFTER_POWERUP 3
#define NOTIFY_DONE 0
#define IS_ERR(p) ((intptr_t)(p)<0 && (intptr_t)(p)>-4096)
#define PTR_ERR(p) ((int)(intptr_t)(p))
#define dev_err(...) ((void)0)
#define dev_info(...) ((void)0)
#define dev_dbg(...) ((void)0)
#define trace_rproc_qcom_event(...) ((void)0)
#define INIT_WORK(w,fn) ((w)->run=fn)
typedef uint32_t u32;
struct mutex {int unused;};
struct work_struct {void (*run)(struct work_struct *);};
struct device {bool child;void *of_node;};
struct platform_device {struct device dev;void *data;};
struct notifier_block {int (*notifier_call)(struct notifier_block*,unsigned long,void*);};
struct notif_data {int enable_ramdump;};
struct qmi_handle {int unused;};
static int initialized,populated,notifiers,releases,early_service,cancelled,depopulated;
static int fail_register,free_count,retained,child_removes;
static void *mem_share_svc_handle;
static uint64_t bootup_request;
static bool ramdump_event;
static unsigned long attrs;
struct mem_blocks {unsigned int client_id,peripheral,size,guarantee,allotted,alloc_request,client_request,guard_band,hyp_mapping,free_memory;void *virtual_addr;uintptr_t phy_addr;};
static void mutex_init(struct mutex*m){}
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static void *devm_kzalloc(struct device*d,size_t n,int f){return calloc(1,n);}
static void platform_set_drvdata(struct platform_device*p,void*d){p->data=d;}
static void *platform_get_drvdata(struct platform_device*p){return p->data;}
static bool of_device_is_compatible(void*n,const char*s){return *(bool*)n;}
static void initialize_client(void){initialized=1;}
static int of_platform_populate(void*a,void*b,void*c,struct device*d){populated=1;return 0;}
static void of_platform_depopulate(struct device*d){depopulated++;populated=0;}
static int memshare_child_probe(struct platform_device*p){return 0;}
static int memshare_child_remove(struct platform_device*p){child_removes++;return 0;}
static void *subsys_notif_register_notifier(const char*s,struct notifier_block*n){if(fail_register)return (void*)(intptr_t)-ENOMEM;notifiers++;return (void*)1;}
static int subsys_notif_unregister_notifier(void*h,struct notifier_block*n){notifiers--;return 0;}
static void memshare_init_worker(struct work_struct*w){if(!initialized||!populated)early_service++;mem_share_svc_handle=malloc(1);}
static bool schedule_work(struct work_struct*w){w->run(w);return true;}
static bool cancel_work_sync(struct work_struct*w){cancelled++;return false;}
static void qmi_handle_release(void*h){releases++;}
static void kfree(void*p){free(p);}
static int mem_share_do_ramdump(void){return 0;}
static int hyp_assign_phys(uintptr_t a,int s,u32*v,int n,int*d,int*p,int k){return -EIO;}
static void dma_free_attrs(struct device*d,int s,void*v,uintptr_t p,unsigned long a){free_count++;}
static void free_client(int i){retained++;}
'''
code=preamble+st('memshare_driver')+';\n'+st('memshare_child')+'''
static struct memshare_driver *memsh_drv;
static struct memshare_child *memsh_child[MAX_CLIENTS];
static struct mem_blocks memblock[MAX_CLIENTS];
static unsigned int num_clients;
'''+fn('modem_notifier_cb(')+'''
static struct notifier_block nb = {.notifier_call=modem_notifier_cb};
'''+fn('memshare_probe(')+fn('memshare_remove(')+r'''
int main(int argc,char**argv){
 struct platform_device p={0},c={0};struct memshare_child child={0};
 p.dev.of_node=&p.dev.child;c.dev.child=true;c.dev.of_node=&c.dev.child;
 if(!strcmp(argv[1],"probe")){
  int rc=memshare_probe(&p);
  printf("probe rc=%d early_service=%d initialized=%d populated=%d notifiers=%d\n",rc,early_service,initialized,populated,notifiers);
  return rc||early_service||!notifiers;
 }
 if(!strcmp(argv[1],"remove")){
  memshare_probe(&p);memshare_remove(&p);
  printf("remove notifiers=%d released=%d cancel=%d depopulate=%d global_null=%d\n",notifiers,releases,cancelled,depopulated,memsh_drv==NULL);
  return notifiers||releases!=1||!cancelled||!depopulated||memsh_drv!=NULL;
 }
 if(!strcmp(argv[1],"child")){
  memshare_probe(&p);memshare_remove(&c);
  printf("child service_alive=%d child_removes=%d released=%d\n",mem_share_svc_handle!=NULL,child_removes,releases);
  return mem_share_svc_handle==NULL||child_removes!=1||releases;
 }
 if(!strcmp(argv[1],"notifier-error")){
  fail_register=1;int rc=memshare_probe(&p);
  printf("notifier-error rc=%d service_alive=%d depopulate=%d global_null=%d\n",rc,mem_share_svc_handle!=NULL,depopulated,memsh_drv==NULL);
  return rc!=-ENOMEM||mem_share_svc_handle!=NULL||!depopulated||memsh_drv!=NULL;
 }
 if(!strcmp(argv[1],"ownership")){
  memshare_probe(&p);child.dev=&p.dev;memsh_child[0]=&child;
  memblock[0].allotted=1;memblock[0].hyp_mapping=1;memblock[0].size=4096;
  modem_notifier_cb(&nb,SUBSYS_AFTER_POWERUP,NULL);
  printf("ownership reclaim_rc=-EIO dma_free=%d forgotten=%d hyp_mapping=%d\n",free_count,retained,memblock[0].hyp_mapping);
  return free_count||retained||!memblock[0].hyp_mapping;
 }
 return 2;
}
'''
(out/'actual-functions.c').write_text(code)
r=subprocess.run(['cc','-std=gnu11','-Werror=implicit-function-declaration','-Wno-unused-function','-o',str(out/'actual-functions'),str(out/'actual-functions.c')],capture_output=True)
sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
failures=0
for scenario in ['probe','remove','child','notifier-error','ownership']:
 r=subprocess.run([str(out/'actual-functions'),scenario],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);print('SCENARIO',scenario,'exit',r.returncode,flush=True);failures+=r.returncode!=0
print('REGRESSION_FAILURES',failures);sys.exit(bool(failures))
