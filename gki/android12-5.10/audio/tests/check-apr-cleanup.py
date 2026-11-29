from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('static void apr_cleanup(');z=s.index('static int apr_probe(',a)
pre=r'''
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#define APR_DEST_MAX 2
#define APR_CLIENT_MAX 2
#define APR_SVC_MAX 4
#define IS_ERR_OR_NULL(p) (!(p))
struct work_struct{int x;};struct mutex{int x;};struct device{int x;};
static struct {struct work_struct add_chld_dev_work;struct device*dev;bool notifier_registered,tal_registered,snd_registered;}state={.notifier_registered=true,.tal_registered=true,.snd_registered=true},*apr_priv=&state;
static struct work_struct apr_cb_work;
static struct {struct mutex lock;void*pil;}q6;
static struct {struct mutex m_lock;struct {struct mutex m_lock;}svc[4];}client[2][2];
static void*apr_reset_workqueue=(void*)1;static void*debugfs_apr_debug;static char*subsys_name="apr_adsp";
static int notify=1,child_pending=1,callback_pending=1,unsafe,removed,transport=1;
static int audio_notifier_deregister(char*s){notify=0;return 0;}
static void subsys_notif_deregister(char*s){notify=0;}
static void cancel_work_sync(struct work_struct*w){if(w==&state.add_chld_dev_work)child_pending=0;if(w==&apr_cb_work)callback_pending=0;}
static void of_platform_depopulate(struct device*d){removed++;if(notify||child_pending||callback_pending)unsafe++;}
static void apr_tal_exit(void){transport=0;}
static void snd_event_client_deregister(struct device*d){}
static void subsystem_put(void*p){}
static void flush_workqueue(void*w){}
static void destroy_workqueue(void*w){}
static void mutex_destroy(struct mutex*m){}
static void debugfs_remove(void*d){}
'''
main=r'''
int main(void){apr_cleanup();printf("APR_CLEANUP notify=%d child_pending=%d cb_pending=%d unsafe=%d removed=%d transport=%d\n",notify,child_pending,callback_pending,unsafe,removed,transport);return notify||child_pending||callback_pending||unsafe||removed!=1||transport;}
'''
(o/'cleanup.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'cleanup'),str(o/'cleanup.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'cleanup')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
