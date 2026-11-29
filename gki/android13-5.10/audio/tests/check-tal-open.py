from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
a=s.index('struct apr_svc_ch_dev *apr_tal_open(');z=s.index('EXPORT_SYMBOL(apr_tal_open)',a)
pre=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#define APR_CLIENT_AUDIO 0
#define APR_DEST_MAX 2
#define APR_DL_SMD 0
#define APR_DL_MAX 1
#define APR_CLIENT_MAX 2
#define APR_CH_CONNECTED 1
#define HZ 250
#define pr_err(...) ((void)0)
#define pr_debug(...) ((void)0)
#define READ_ONCE(x) (x)
struct mutex{int x;};struct spinlock{int x;};
typedef void(*apr_svc_cb_fn)(void);
struct apr_svc_ch_dev{void*handle;int channel_state,wait;struct mutex m_lock;struct spinlock r_lock;apr_svc_cb_fn func;void*priv;};
static struct apr_svc_ch_dev apr_svc_ch[1][2][2];
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static void spin_lock_irqsave(struct spinlock*s,unsigned long f){}
static void spin_unlock_irqrestore(struct spinlock*s,unsigned long f){}
static int wait_ready(void){apr_svc_ch[0][0][0].channel_state=APR_CH_CONNECTED;apr_svc_ch[0][0][0].handle=(void*)1;return 21;}
#define wait_event_timeout(w,c,t) wait_ready()
static void cb(void){}
'''
main=r'''
int main(void){void*p=apr_tal_open(0,0,0,cb,(void*)2);printf("APR_TAL_WAIT handle=%d callback=%d connected=%d\n",p!=NULL,apr_svc_ch[0][0][0].func==cb,apr_svc_ch[0][0][0].channel_state);return !p||apr_svc_ch[0][0][0].func!=cb;}
'''
(o/'open.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'open'),str(o/'open.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'open')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
