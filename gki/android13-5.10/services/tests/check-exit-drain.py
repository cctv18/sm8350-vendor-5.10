from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
def fn(name):
 pos=s.index(name+'(');a=s.rfind('static ',0,pos);z=s.index('{',pos);d=1;i=z+1
 while d:
  d+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]
pre=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define __exit
#define WRITE_ONCE(v,n) ((v)=(n))
#define READ_ONCE(v) (v)
#define list_for_each_entry_safe(p,t,h,field) for(p=&object,t=NULL;p;p=NULL)
#define list_first_entry(h,type,field) (&object)
#define IS_ERR_OR_NULL(p) (!(p)||((intptr_t)(p)<0&&(intptr_t)(p)>-4096))
struct list_head{int n;};struct mutex{int x;};struct work_struct{int x;};
struct workqueue_struct{int x;};struct notifier_block{int x;};struct srcu_notifier_head{int srcu;};
struct qmi_handle{struct workqueue_struct*wq;};
struct qmi_client_info{struct list_head list;struct qmi_handle clnt_handle;struct work_struct new_server,del_server;struct workqueue_struct*ind_ack_wq,*svc_event_wq;void*ssr_handle;struct notifier_block ssr_notifier;bool stopping;};
struct service_notif_info{struct list_head list;struct srcu_notifier_head service_notif_rcvr_list;};
static struct workqueue_struct qmiq,svcq,ackq;
static struct qmi_client_info object={.clnt_handle={&qmiq},.ind_ack_wq=&ackq,.svc_event_wq=&svcq,.ssr_handle=(void*)1};
static struct list_head qmi_client_list={1},service_list={0};static struct mutex qmi_list_lock,service_list_lock;
static int notifiers=1,qmi_alive=1,destroyed,freed,unsafe,drained;
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static int list_empty(struct list_head*h){return !h->n;}
static void list_del(struct list_head*h){qmi_client_list.n=0;}
static void list_del_init(struct list_head*h){qmi_client_list.n=0;}
static int subsys_notif_unregister_notifier(void*h,struct notifier_block*n){notifiers--;return 0;}
static void flush_workqueue(struct workqueue_struct*w){drained++;if(w==&svcq||w==&ackq){if(!qmi_alive)unsafe++;}}
static void qmi_handle_release(struct qmi_handle*h){qmi_alive=0;}
static void flush_work(struct work_struct*w){}
static void cancel_work_sync(struct work_struct*w){}
static void destroy_workqueue(struct workqueue_struct*w){destroyed++;}
static void cleanup_srcu_struct(int*p){}
static void srcu_cleanup_notifier_head(struct srcu_notifier_head*h){}
static void kfree(void*p){if(p==&object){freed++;if(notifiers||qmi_alive||destroyed!=2)unsafe++;}}
'''
extra=fn('service_notifier_release_client') if 'service_notifier_release_client(' in s else ''
exitcode=fn('service_notifier_exit')
# The list fixture has one QMI client and no service heads to destroy.
exitcode=exitcode.replace('list_for_each_entry_safe(service_notif, next, &service_list, list)', 'for (service_notif = NULL; service_notif; service_notif = NULL)')
main=r'''
int main(void){service_notifier_exit();printf("EXIT_DRAIN notifier=%d qmi_alive=%d destroyed=%d freed=%d unsafe=%d drained=%d\n",notifiers,qmi_alive,destroyed,freed,unsafe,drained);return notifiers||qmi_alive||destroyed!=2||freed!=1||unsafe||drained<3;}
'''
(o/'exit.c').write_text(pre+extra+exitcode+main);r=subprocess.run(['cc','-std=gnu11','-Werror=implicit-function-declaration','-o',str(o/'exit'),str(o/'exit.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'exit')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
