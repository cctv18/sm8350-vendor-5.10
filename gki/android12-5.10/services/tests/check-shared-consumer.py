from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('int service_notif_unregister_notifier(');z=s.index('EXPORT_SYMBOL(service_notif_unregister_notifier)',a)
pre=r'''
#include <stdio.h>
#include <errno.h>
#include <stdint.h>
#define THIS_MODULE ((void*)1)
#define IS_ERR_OR_NULL(p) (!(p)||((intptr_t)(p)<0&&(intptr_t)(p)>-4096))
struct mutex{int x;};struct notifier_block{int id;};struct srcu_notifier_head{int consumers;};
struct service_notif_info{struct srcu_notifier_head service_notif_rcvr_list;};
static struct mutex notif_add_lock;static int removed,put_count,refs=2;
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static int srcu_notifier_chain_unregister(struct srcu_notifier_head*h,struct notifier_block*n){if(!h->consumers)return -ENOENT;h->consumers--;return 0;}
static void remove_service_notif(struct service_notif_info*s){removed++;}
static void module_put(void*m){put_count++;refs--;}
'''
main=r'''
int main(void){struct service_notif_info service={.service_notif_rcvr_list={2}};struct notifier_block a={1},b={2};
 int r1=service_notif_unregister_notifier(&service,&a);
 printf("first rc=%d live_consumers=%d removed=%d refs=%d\n",r1,service.service_notif_rcvr_list.consumers,removed,refs);
 int bad=r1||removed||service.service_notif_rcvr_list.consumers!=1||refs!=1;
 int r2=service_notif_unregister_notifier(&service,&b);
 printf("last rc=%d live_consumers=%d removed=%d refs=%d\n",r2,service.service_notif_rcvr_list.consumers,removed,refs);
 return bad||r2||removed||refs;
}
'''
(o/'shared.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-Werror=implicit-function-declaration','-o',str(o/'shared'),str(o/'shared.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'shared')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
