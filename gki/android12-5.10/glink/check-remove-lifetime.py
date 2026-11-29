from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir()
m=re.search(r'void qcom_glink_native_remove\(.*?\n\}',s,re.S);assert m
pre=r'''
#include <stdio.h>
#include <stdbool.h>
struct device {int n;};struct idr {int n;};struct worker {int n;};
struct refcount {int n;};struct glink_channel {struct refcount refcount;};
struct qcom_glink {int irq;struct device *dev;struct idr lcids,rcids;struct worker kworker;void *task,*mbox_chan;};
static bool drained,cancelled,violation,reset;
static void qcom_glink_early_ssr_notify(struct qcom_glink*g){(void)g;reset=true;}
static void disable_irq(int irq){(void)irq;}
static void devm_free_irq(struct device*d,int irq,void*p){(void)d;(void)irq;(void)p;drained=true;}
static void qcom_glink_cancel_rx_work(struct qcom_glink*g){(void)g;cancelled=true;if(!drained)violation=true;}
static int qcom_glink_remove_device(struct device*d,void*p){(void)d;(void)p;return 0;}
static int device_for_each_child(struct device*d,void*p,int(*cb)(struct device*,void*)){(void)d;(void)p;(void)cb;return 0;}
#define dev_warn(...) do {}while(0)
#define idr_for_each_entry(i,c,id) for((c)=0,(id)=0;(c)!=0;(c)=0)
static void qcom_glink_channel_release(struct refcount*r){(void)r;}
static void kref_put(struct refcount*r,void(*cb)(struct refcount*)){(void)r;(void)cb;}
static void idr_remove(struct idr*i,int id){(void)i;(void)id;}
static void idr_destroy(struct idr*i){(void)i;}
static void kthread_flush_worker(struct worker*w){(void)w;}
static void kthread_stop(void*t){(void)t;}
static void qcom_glink_pipe_reset(struct qcom_glink*g){(void)g;}
static void mbox_free_channel(void*p){(void)p;}
'''
test=r'''
int main(void){struct device d={0};struct qcom_glink g={.irq=4,.dev=&d};qcom_glink_native_remove(&g);
printf("GLINK_IRQ_DRAINED=%d CANCELLED=%d RESET=%d TEARDOWN_VIOLATION=%d\n",drained,cancelled,reset,violation);
if(!drained||!cancelled||!reset||violation)return 1;
drained=cancelled=reset=violation=false;g.irq=-1;qcom_glink_native_remove(&g);
printf("GLINK_UNSTARTED_IRQ_SAFE=%d\n",!drained&&cancelled&&reset);
return drained||!cancelled||!reset;}
'''
(out/'lifetime-host.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-but-set-variable',str(out/'lifetime-host.c'),'-o',str(out/'lifetime-host')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'lifetime-host')]).returncode)
