from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('static int audio_notifier_service_cb(');z=s.index('static int audio_notifier_pdr_adsp_cb(',a)
pre=r'''
#include <stdio.h>
#define NOTIFY_OK 1
#define WRITE_ONCE(a,b) ((a)=(b))
#define pr_debug(...) ((void)0)
#define pr_err(...) ((void)0)
struct mutex{int x;};struct srcu_notifier_head{int x;};
struct audio_notifier_cb_data{int service,domain;};
static struct {int state;struct srcu_notifier_head client_nb_list;}service_data[2][2];
static struct mutex notifier_mutex;static int registry_locked=1,blocked,events;
static int audio_notifier_convert_opcode(unsigned long a,unsigned long*b){*b=1;return 0;}
static void mutex_lock(struct mutex*m){if(registry_locked)blocked++;}
static void mutex_unlock(struct mutex*m){}
static int srcu_notifier_call_chain(struct srcu_notifier_head*h,unsigned long a,void*b){events++;return 0;}
'''
main=r'''
int main(void){int r=audio_notifier_service_cb(1,0,0);printf("AUDIO_NOTIFIER_DRAIN callback_rc=%d lock_cycles=%d delivered=%d state=%d\n",r,blocked,events,service_data[0][0].state);return r!=NOTIFY_OK||blocked||events!=1||service_data[0][0].state!=1;}
'''
(o/'callback.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'callback'),str(o/'callback.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'callback')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
