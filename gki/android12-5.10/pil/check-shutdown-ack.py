from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir()
m=re.search(r'int sysmon_send_shutdown\(.*?\n\}',s,re.S);assert m
pre=r"""
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include <errno.h>
struct lock {int n;};struct completion {int n;};struct qmi_handle {int n;};struct qmi_txn {int n;};
struct subsys_desc {const char *name;int shutdown_ack_irq;struct completion shutdown_ack;};
struct qmi_resp {int result,error;};struct qmi_ssctl_shutdown_resp_msg {struct qmi_resp resp;};
struct sysmon_qmi_data {const char *name;int instance_id;bool connected;struct qmi_handle clnt_handle;int ssctl;};
static struct sysmon_qmi_data mock_data={.name="adsp",.instance_id=20,.connected=true};
static struct lock sysmon_list_lock;static int sysmon_list;static int wait_result,remote_error,ack_result,wait_calls;static struct qmi_ssctl_shutdown_resp_msg *response;
#define QMI_RESP_BIT_SHIFT(x) ((x)<<16)
#define QMI_RESULT_SUCCESS_V01 0
#define QMI_SSCTL_SHUTDOWN_REQ_V02 0x21
#define QMI_SSCTL_EMPTY_MSG_LENGTH 0
#define SERVER_TIMEOUT 500
#define list_for_each_entry(p,l,m) for((p)=&mock_data;(p);(p)=NULL)
#define pr_err(...) do {} while(0)
#define pr_debug(...) do {} while(0)
static void mutex_lock(struct lock*l){(void)l;}
static void mutex_unlock(struct lock*l){(void)l;}
static void reinit_completion(struct completion*c){(void)c;}
static int sysmon_send_shutdown_no_qmi(struct subsys_desc*d){(void)d;return -ENODEV;}
static int qmi_ssctl_shutdown_resp_msg_ei[1],qmi_ssctl_shutdown_req_msg_ei[1];
static int qmi_txn_init(struct qmi_handle*h,struct qmi_txn*t,void*e,void*d){(void)h;(void)t;(void)e;response=d;return 0;}
static int qmi_send_request(struct qmi_handle*h,void*a,struct qmi_txn*t,int id,int len,void*e,void*d){(void)h;(void)a;(void)t;(void)id;(void)len;(void)e;(void)d;return 0;}
static void qmi_txn_cancel(struct qmi_txn*t){(void)t;}
static int qmi_txn_wait(struct qmi_txn*t,int timeout){(void)t;(void)timeout;response->resp.result=remote_error;return wait_result;}
static int msecs_to_jiffies(int n){return n;}
static int wait_for_shutdown_ack(struct subsys_desc*d){(void)d;wait_calls++;return ack_result;}
"""
test=r"""
static int check(const char*name,int irq,int transport,int remote,int ack,int expected,int waits){struct subsys_desc d={.name="adsp",.shutdown_ack_irq=irq};wait_result=transport;remote_error=remote;ack_result=ack;wait_calls=0;int r=sysmon_send_shutdown(&d);printf("%s result=%d wait_calls=%d expected=%d/%d\n",name,r,wait_calls,expected,waits);return r!=expected||wait_calls!=waits;}
int main(void){int errors=0;
errors+=check("NO_IRQ_VALID_RESPONSE",0,7,0,-110,0,0);
errors+=check("NO_IRQ_TRANSPORT_ERROR",0,-5,0,-110,-5,0);
errors+=check("NO_IRQ_RESPONSE_TIMEOUT",0,-110,0,-110,-110,0);
errors+=check("NO_IRQ_REMOTE_ERROR",0,7,1,-110,-EREMOTEIO,0);
errors+=check("IRQ_ACK_RECEIVED",42,7,0,4,0,1);
errors+=check("IRQ_ACK_TIMEOUT",42,7,0,-110,-110,1);
errors+=check("IRQ_ACK_AFTER_RESPONSE_TIMEOUT",42,-110,0,4,0,1);
return errors?1:0;}
"""
(o/'check.c').write_text(pre+m.group()+'\n'+test);r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable',str(o/'check.c'),'-o',str(o/'check')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(o/'check')]).returncode)
