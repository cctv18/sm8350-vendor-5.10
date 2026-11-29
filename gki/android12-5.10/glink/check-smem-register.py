from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir();m=re.search(r'static int glink_probe_smem_reg\(.*?\n\}',s,re.S);assert m
pre=r"""
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
struct device {int n;};struct device_node {int n;};struct edge_info {struct device *dev;struct device_node *node;const char *ssr_label;void *glink;};
static int register_error,start_error,registered,started,removed;static int object;
#define IS_ERR_OR_NULL(p) (!(p)||(intptr_t)(p)<0)
#define IS_ERR(p) ((intptr_t)(p)<0)
#define PTR_ERR(p) ((long)(p))
#define GLINK_ERR(...) do {} while (0)
#define GLINK_INFO(...) do {} while (0)
static void *qcom_glink_smem_register(struct device*d,struct device_node*n){(void)d;(void)n;registered++;return register_error?(void*)(intptr_t)register_error:&object;}
static int qcom_glink_smem_start(void*p){(void)p;started++;return start_error;}
static void qcom_glink_smem_unregister(void*p){(void)p;removed++;}
"""
test=r"""
static int check(const char*name,int regerr,int starterr,int expected,int expect_start,int expect_removed){struct device d={0};struct edge_info e={.dev=&d,.ssr_label="adsp"};register_error=regerr;start_error=starterr;registered=started=removed=0;int r=glink_probe_smem_reg(&e);printf("%s result=%d registered=%d started=%d removed=%d active=%d\n",name,r,registered,started,removed,e.glink!=NULL);return r!=expected||started!=expect_start||removed!=expect_removed||(r&&e.glink);}
int main(void){int bad=0;bad+=check("READY",0,0,0,1,0);bad+=check("REGISTER_FAIL",-12,0,-12,0,0);bad+=check("START_FAIL",0,-16,-16,1,1);return bad?1:0;}
"""
(o/'check.c').write_text(pre+m.group()+'\n'+test);r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function',str(o/'check.c'),'-o',str(o/'check')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(o/'check')]).returncode)
