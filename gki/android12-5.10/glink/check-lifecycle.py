from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir();m=re.search(r'static int glink_probe_ssr_cb\(.*?\n\}',s,re.S);assert m
pre=r"""
#include <stddef.h>
#include <stdio.h>
struct notifier_block {int n;};struct edge_info {struct notifier_block nb;const char *ssr_label;void *glink;int (*register_fn)(struct edge_info*);void (*unregister_fn)(struct edge_info*);};
#define container_of(p,t,m) ((t*)((char*)(p)-offsetof(t,m)))
#define GLINK_INFO(...) do {}while(0)
#define SUBSYS_BEFORE_POWERUP 1
#define SUBSYS_AFTER_POWERUP 2
#define SUBSYS_AFTER_SHUTDOWN 3
#define SUBSYS_POWERUP_FAILURE 4
#define NOTIFY_DONE 0
static int notifier_from_errno(int e){return e;}
static int registered,removed,error;static int object;
static int reg(struct edge_info*e){registered++;if(error)return error;e->glink=&object;return 0;}
static void unreg(struct edge_info*e){if(e->glink)removed++;e->glink=NULL;}
"""
test=r"""
int main(void){struct edge_info e={.ssr_label="adsp",.register_fn=reg,.unregister_fn=unreg};
glink_probe_ssr_cb(&e.nb,SUBSYS_BEFORE_POWERUP,NULL);printf("BEFORE_POWER registered=%d active=%d\n",registered,e.glink!=NULL);if(registered!=1||!e.glink)return 1;
glink_probe_ssr_cb(&e.nb,SUBSYS_AFTER_POWERUP,NULL);if(registered!=1)return 1;
glink_probe_ssr_cb(&e.nb,SUBSYS_AFTER_SHUTDOWN,NULL);printf("AFTER_SHUTDOWN removed=%d active=%d\n",removed,e.glink!=NULL);if(removed!=1||e.glink)return 1;
error=-12;int ret=glink_probe_ssr_cb(&e.nb,SUBSYS_BEFORE_POWERUP,NULL);printf("REGISTER_ERROR notifier=%d\n",ret);if(ret!=-12||e.glink)return 1;
return 0;}
"""
(o/'check.c').write_text(pre+m.group()+'\n'+test);r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-parameter',str(o/'check.c'),'-o',str(o/'check')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(o/'check')]).returncode)
