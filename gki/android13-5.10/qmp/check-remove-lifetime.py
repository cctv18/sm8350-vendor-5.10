from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir()
m=re.search(r'static int qmp_mbox_remove\(.*?\n\}',s,re.S);assert m
pre=r"""
#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>
struct platform_device {int dev;};struct ctrl {int n;};struct work {int n;};
struct pkt {void *data;};struct qmp_mbox {struct ctrl ctrl;struct work dwork,tx_work;struct pkt rx_pkt;};
struct qmp_device {int rx_irq_line;bool irq_requested,irq_wake_enabled;void *mbox_chan,*qmp;struct qmp_mbox *mboxes;};
static struct qmp_device g;static int irq_free,wake_off,work_drain,delayed_drain,channel_free,map_free,rx_free,unregistered,violation;
static void *platform_get_drvdata(struct platform_device*p){(void)p;return &g;}
#define dev_warn(...) do {} while (0)
static int qmp_link_shutdown(struct qmp_mbox*m){(void)m;return 0;}
static void disable_irq(int i){(void)i;}
static void disable_irq_wake(int i){(void)i;wake_off++;}
static void devm_free_irq(void*d,int i,void*p){(void)d;(void)i;(void)p;irq_free++;}
static void irq_dispose_mapping(int i){(void)i;map_free++;}
static void cancel_work_sync(struct work*w){(void)w;work_drain++;}
static void cancel_delayed_work_sync(struct work*w){(void)w;delayed_drain++;}
static void mbox_controller_unregister(struct ctrl*c){(void)c;unregistered++;}
static void mbox_free_channel(void*c){(void)c;channel_free++;}
static void kfree(void*p){(void)p;rx_free++;if(!g.qmp&&!delayed_drain)violation++;if(g.qmp&&!work_drain)violation++;}
#define IS_ERR_OR_NULL(p) (!(p) || (p)==(void*)-1)
#define list_for_each_entry(m,h,l) for((m)=*(h);(m);(m)=NULL)
"""
test=r"""
int main(void){struct platform_device p={0};struct qmp_mbox b={0};
g=(struct qmp_device){.rx_irq_line=9,.irq_requested=true,.irq_wake_enabled=true,.mbox_chan=&b,.mboxes=&b};
qmp_mbox_remove(&p);printf("DIRECT irq_free=%d wake_off=%d delayed_drain=%d channel_free=%d map_free=%d rx_free=%d violation=%d\n",irq_free,wake_off,delayed_drain,channel_free,map_free,rx_free,violation);
if(irq_free!=1||wake_off!=1||delayed_drain!=1||channel_free!=1||map_free!=1||violation)return 1;
irq_free=wake_off=work_drain=delayed_drain=channel_free=map_free=rx_free=unregistered=violation=0;
g=(struct qmp_device){.qmp=&b,.mboxes=&b};qmp_mbox_remove(&p);
printf("SHIM irq_free=%d work_drain=%d delayed_drain=%d violation=%d\n",irq_free,work_drain,delayed_drain,violation);
if(irq_free||work_drain!=1||delayed_drain||violation)return 1;
irq_free=wake_off=work_drain=delayed_drain=channel_free=map_free=rx_free=unregistered=violation=0;
g=(struct qmp_device){.rx_irq_line=9,.mbox_chan=(void*)-1,.mboxes=&b};qmp_mbox_remove(&p);
printf("REQUEST_FAILURE irq_free=%d wake_off=%d delayed_drain=%d map_free=%d\n",irq_free,wake_off,delayed_drain,map_free);
return irq_free||wake_off||delayed_drain!=1||map_free!=1||channel_free;}
"""
(out/'check.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function',str(out/'check.c'),'-o',str(out/'check')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'check')]).returncode)
