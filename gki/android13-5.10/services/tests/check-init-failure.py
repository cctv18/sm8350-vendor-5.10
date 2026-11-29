from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('static int init_service_locator(');z=s.index('int get_service_location(',a)
pre=r'''
#include <stdio.h>
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#define LOCATOR_NOT_PRESENT 0
#define QMI_SERVREG_LOC_GET_DOMAIN_LIST_RESP_MSG_V01_MAX_MSG_LEN 2389
#define SERVREG_LOC_SERVICE_ID_V01 64
#define SERVREG_LOC_SERVICE_VERS_V01 1
#define SERVREG_LOC_SERVICE_INSTANCE_ID 1
#define LOCATOR_SERVICE_TIMEOUT 300000
#define pr_err(...) ((void)0)
#define pr_info(...) ((void)0)
#define msecs_to_jiffies(t) (t)
struct mutex{int n;};struct completion{int n;};struct qmi_handle{int n;};
static struct mutex service_init_mutex;static unsigned int locator_status=1;
static bool service_inited,locator_handle_ready;
static struct {bool connected;struct completion service_available;struct qmi_handle clnt_handle;} service_locator;
static int server_ops,opened,released,lookup_error;static long wait_result;
static int mutex_lock_interruptible(struct mutex*m){return 0;}
static void mutex_unlock(struct mutex*m){}
static void init_completion(struct completion*c){}
static int qmi_handle_init(struct qmi_handle*q,int n,void*ops,void*h){opened++;return 0;}
static int qmi_add_lookup(struct qmi_handle*q,int s,int v,int i){return lookup_error;}
static void qmi_handle_release(struct qmi_handle*q){released++;}
static long wait_for_completion_interruptible_timeout(struct completion*c,long t){return wait_result;}
'''
main=r'''
int main(int argc,char**argv){
 if(!strcmp(argv[1],"lookup"))lookup_error=-EIO;
 int r=init_service_locator();
 printf("LOCATOR_INIT %s ret=%d opened=%d released=%d ready=%d inited=%d\n",argv[1],r,opened,released,locator_handle_ready,service_inited);
 return r!=(lookup_error?-EIO:-ETIME)||opened!=1||released!=1||locator_handle_ready||service_inited;
}
'''
(o/'init.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'init'),str(o/'init.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
bad=0
for name in ['timeout','lookup']:
 r=subprocess.run([str(o/'init'),name],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);bad+=r.returncode!=0
sys.exit(bool(bad))
