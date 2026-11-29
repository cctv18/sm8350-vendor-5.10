from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir()
m=re.search(r'static int qcom_smp2p_remove\(.*?\n\}',s,re.S);assert m
pre=r'''
#include <stdio.h>
#include <stdbool.h>
struct dev {int x;};struct platform_device {struct dev dev;};
struct node {int n;};struct state {unsigned valid_entries;};
struct smp2p_entry {struct node node;void *domain,*state;};
struct qcom_smp2p {void *ws;int irq;struct node inbound,outbound;void *mbox_chan,*irq_devname;struct state *out;};
static struct state output;
static struct qcom_smp2p context={.out=&output};
static bool drained,violation,wake_disabled;
static struct qcom_smp2p *platform_get_drvdata(struct platform_device *p){(void)p;return &context;}
static void disable_irq_wake(int irq){(void)irq;wake_disabled=true;}
static void devm_free_irq(struct dev*d,int irq,void*p){(void)d;(void)irq;(void)p;drained=true;}
static void wakeup_source_unregister(void*p){(void)p;if(!drained)violation=true;}
#define list_for_each_entry_safe(e,n,h,f) for ((e)=0,(n)=0;(e)!=0;(e)=0)
static void irq_domain_remove(void*p){(void)p;if(!drained)violation=true;}
static void qcom_smem_state_unregister(void*p){(void)p;if(!drained)violation=true;}
static void kfree(void*p){(void)p;if(!drained)violation=true;}
static void mbox_free_channel(void*p){(void)p;if(!drained)violation=true;}
'''
test=r'''
int main(void){struct platform_device p={0};int r=qcom_smp2p_remove(&p);
printf("IRQ_DRAINED=%d WAKE_DISABLED=%d ASYNC_TEARDOWN_VIOLATION=%d REMOVE=%d\n",drained,wake_disabled,violation,r);
return r||violation||!drained||!wake_disabled;}
'''
(out/'lifetime-host.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-but-set-variable',str(out/'lifetime-host.c'),'-o',str(out/'lifetime-host')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'lifetime-host')]).returncode)
